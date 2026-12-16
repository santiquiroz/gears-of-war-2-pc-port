// gow2 - ReXGlue Recompiled Project
//
// Native frontend S2a, game side (docs/superpowers/specs/2026-10-23-full-native-renderer-design.md, "S2 design";
// device offsets from docs/NATIVE_RENDERER_DEVICE_LAYOUT.md). After DrawIndexed (sub_82980B20) writes its DRAW_INDX
// packet, the packet is rewritten in place into a NOP of the same length carrying 'NATV' and a host pointer to a
// NativeDrawSnapshot of the device state, so the command processor sees the draw in ring order. The ALU constants
// come from a mirror fed by the two functions that emit them, kept as 128 copy-on-write blocks of 16 dwords.
// S2b+c: with gow2_native_frontend_suppress, the state, constant and shader packets the same call wrote before the
// DRAW_INDX become NOPs too (PlanSuppression), and the snapshot carries the shaders and the remaining groups.

#include "gow2_native_frontend_snapshot.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <thread>
#if !defined(_WIN32)
#include <dlfcn.h>
#endif
#include <algorithm>
#include <vector>
#if defined(_WIN32)
#include <windows.h>
#include <dbghelp.h>
#include <tlhelp32.h>
#endif
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#if defined(__ANDROID__)
#include <sys/system_properties.h>
#include "gow2_vulkan_probe.h"
#endif

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/ppc.h>
#include <rex/ppc/func.h>

#include "gow2_engine_tick.h"
#include "gow2_guest.h"

REXCVAR_DEFINE_STRING(gow2_native_frontend, "auto", "Display",
                      "Native frontend: DrawIndexed draws reach the GPU from the device state instead of the "
                      "library's packets. auto (off on PC and on Mali phones, on on other phones), on or off. "
                      "Read once at start.");
REXCVAR_DEFINE_BOOL(gow2_native_frontend_suppress, true, "Display",
                    "Native frontend: turn the library's state, constant and shader packets of each rewritten "
                    "draw into NOPs, so they reach the GPU only from the snapshot. Read once at start.");
REXCVAR_DEFINE_BOOL(gow2_direct_draws, false, "Testing",
                     "Experimental direct executor (docs/NATIVE_RENDERER_GPULESS_STUDY.md, SDK 0120): the "
                     "guest stops submitting PM4 packets (device flags byte +10940 bit 0x80), draws captured "
                     "by the native frontend are queued straight to the command processor, swaps are queued "
                     "from the Swap hook, and fence waits flush the queue before completing. Needs the native "
                     "frontend on. Off keeps the packet path.");
REXCVAR_DEFINE_BOOL(gow2_native_frontend_timing, false, "Testing",
                    "Native frontend: time the hook work on the game's render thread (snapshots and packet walk "
                    "after each draw call, constant mirror) and log it with the NATIVEFRONT game line.");

// tools/native/native_probe.cpp hooks the same functions; CMake defines GOW2_NATIVE_PROBE_BUILD when it adds it.
#if !defined(GOW2_NATIVE_PROBE_BUILD)

namespace rex::glue::native_frontend {
namespace {

using rex::glue::guest::LoadU32;
using rex::glue::guest::LoadU8;
using rex::glue::guest::StoreU32;
using rex::glue::guest::StoreU8;
// Spike diagnostics: shared counters the watchdog thread snapshots (see below).
inline std::atomic<uint64_t> g_spike_calls_bf40{0};
inline std::atomic<uint64_t> g_spike_calls_de88{0};
inline std::atomic<uint64_t> g_spike_calls_e2e0{0};
inline std::atomic<uint64_t> g_spike_calls_d430{0};
inline std::atomic<uint64_t> g_spike_calls_c2a0{0};
inline std::atomic<uint32_t> g_spike_render_thread{0};
inline std::atomic<bool> g_direct_gate_applied{false};
inline std::atomic<uint64_t> g_direct_ticks{0};
inline std::atomic<bool> g_direct_swap_queued{false};
inline std::atomic<uint32_t> g_direct_last_device{0};
void DirectGateTick(const PPCContext&, uint8_t*) {
  g_direct_ticks.fetch_add(1, std::memory_order_relaxed);
}
[[maybe_unused]] const bool kDirectGateTickRegistered = (AddEngineTickListener(&DirectGateTick), true);

// Direct-draw exports from rexgpu-xenos (SDK 0120), resolved lazily once the GPU plugin is loaded.
using PFN_Gow2DirectQueueSnapshot = int32_t (*)(const void*, uint32_t);
using PFN_Gow2DirectQueueSwap = int32_t (*)(uint32_t, uint32_t, uint32_t);
using PFN_Gow2DirectFlush = uint64_t (*)();
PFN_Gow2DirectQueueSnapshot g_direct_queue_snapshot = nullptr;
PFN_Gow2DirectQueueSwap g_direct_queue_swap = nullptr;
PFN_Gow2DirectFlush g_direct_flush = nullptr;
using PFN_Gow2DirectSetGate = void (*)(int32_t);
PFN_Gow2DirectSetGate g_direct_set_gate = nullptr;
bool g_direct_resolved = false;
void ResolveDirectExports() {
  if (g_direct_resolved) return;
  g_direct_resolved = true;
auto sym = [](const char* name) -> void* {
#if defined(_WIN32)
    static HMODULE mod = GetModuleHandleA("rexgpu-xenos.dll");
#else
    static void* mod = RTLD_DEFAULT;
#endif
    if (!mod) return nullptr;
#if defined(_WIN32)
    return reinterpret_cast<void*>(GetProcAddress(mod, name));
#else
    return dlsym(mod, name);
#endif
  };
  g_direct_queue_snapshot = reinterpret_cast<PFN_Gow2DirectQueueSnapshot>(sym("Gow2DirectQueueSnapshot"));
  g_direct_queue_swap = reinterpret_cast<PFN_Gow2DirectQueueSwap>(sym("Gow2DirectQueueSwap"));
  g_direct_flush = reinterpret_cast<PFN_Gow2DirectFlush>(sym("Gow2DirectFlush"));
  g_direct_set_gate = reinterpret_cast<PFN_Gow2DirectSetGate>(sym("Gow2DirectSetGate"));
  REXLOG_INFO("GPULESS direct exports: snapshot={} swap={} flush={}", g_direct_queue_snapshot != nullptr,
              g_direct_queue_swap != nullptr, g_direct_flush != nullptr);
}


constexpr uint32_t kFramesPerReport = 300;
constexpr uint32_t kBlocks = 128;          // 0x4000-0x47FF: 2048 dwords
constexpr uint32_t kBlockDwords = 16;
constexpr uint32_t kMirrorDwords = kBlocks * kBlockDwords;
constexpr uint32_t kArenaCount = 4;        // the command processor runs at most 2 frames behind
// 4096 overflowed by ~230 draws a frame near the gas canisters of Act 1 (issue #26 log, arena_full); chunks are
// allocated on demand, so the cap only costs memory where a frame has that many draws (~2.6 KB each).
constexpr uint32_t kMaxSnapshotsPerArena = 8192;
constexpr size_t kBlockBytes = kBlockDwords * sizeof(uint32_t);
constexpr size_t kChunkBytes = size_t(1) << 20;
constexpr size_t kArenaCapBytes = size_t(kMaxSnapshotsPerArena) * (sizeof(NativeDrawSnapshot) + 64 * 1024);

// Device shadows (NATIVE_RENDERER_DEVICE_LAYOUT.md sections 2-4).
constexpr uint32_t kDevWritePointer = 48;
constexpr uint32_t kDevPendingWritePointer = 13444;  // sub_82980210/sub_8297FD30 leave the new write pointer here; the caller commits it to dev+48
constexpr uint32_t kDevFetch = 1152;
constexpr uint32_t kDevSurf = 10368;
constexpr uint32_t kDevScissorTl = 10436;
constexpr uint32_t kDevScissorBr = 10440;
constexpr uint32_t kDevVp = 10444;
constexpr uint32_t kDevProg = 10528;
constexpr uint32_t kDevRs = 10548;
constexpr uint32_t kDevG2280 = 10596;
constexpr uint32_t kDevG2300 = 10680;
constexpr uint32_t kDevG2380 = 10832;
constexpr uint32_t kDevG2388 = 10272;
constexpr uint32_t kDevBoolConsts = 10112;
constexpr uint32_t kDevShaderA = 12692;  // pixel shader object
constexpr uint32_t kDevShaderB = 12696;  // vertex shader object

#if defined(__ANDROID__)
bool IsMaliGpu() {
  char egl[PROP_VALUE_MAX]{};
  __system_property_get("ro.hardware.egl", egl);
  char vulkan[PROP_VALUE_MAX]{};
  __system_property_get("ro.hardware.vulkan", vulkan);
  const std::string_view props[]{egl, vulkan};
  for (const auto value : props)
    if (value.find("mali") != std::string_view::npos) return true;
  // An Adreno with a custom Turnip driver must not probe: that would also load the system driver.
  for (const auto value : props)
    if (value.find("adreno") != std::string_view::npos) return false;
  return HasArmGpu(ListVulkanDevices());
}
#endif

bool AutoOn() {
#if defined(__ANDROID__)
  return !IsMaliGpu();
#else
  return false;
#endif
}

bool Enabled() {
  // Read once: the mirror only stays right if it sees every constant write from the start.
  static const bool enabled = [] {
    const std::string mode = REXCVAR_GET(gow2_native_frontend);
    // auto: off on PC (42 % of the frame, RX 7800 XT 0.3.8: 151 fps on, 263 off) and on Mali (far fewer stutters
    // off, #27); on on other phones (Adreno 825 Turnip, #33: 60 fps on, 23-30 fps and VK_ERROR_DEVICE_LOST off).
    const bool on = mode == "on" || (mode == "auto" && AutoOn());
#if defined(__ANDROID__)
    if (mode == "auto") {
      REXLOG_INFO("NATIVEFRONT game gow2_native_frontend '{}' -> {} (Mali GPU: {})", mode, on ? "on" : "off",
                  on ? "no" : "yes");
      return on;
    }
#endif
    REXLOG_INFO("NATIVEFRONT game gow2_native_frontend '{}' -> {}", mode, on ? "on" : "off");
    return on;
  }();
  return enabled;
}

bool Suppress() {
  static const bool suppress = [] {
    const bool on = REXCVAR_GET(gow2_native_frontend_suppress);
    REXLOG_INFO("NATIVEFRONT game gow2_native_frontend_suppress -> {}", on ? "on" : "off");
    return on;
  }();
  return suppress;
}

// The shader formulas below are copies of the ones verified in tools/native/native_probe.cpp.

// The physical-address fixup the library applies before putting an address in a packet (120.cpp:20504-20510):
// clrlwi 3, plus 0x1000 when the top 12 bits are >= 0xE00.
uint32_t PhysicalAddress(uint32_t address) {
  return (address & 0x1FFFFFFFu) + ((((address >> 20) + 512u) & 0x1000u));
}

// A (dev+12692), IM_LOAD in sub_8298F600 (120.cpp:20489-20530): [Phys(*(S_A+40) + *(A+24)), *(S_A+44) >> 2] with
// S_A = A + *(A+64).
void MicrocodeOfA(const uint8_t* base, uint32_t a, uint32_t& address, uint32_t& dwords) {
  const uint32_t s = a + LoadU32(base, a + 64);
  address = PhysicalAddress(LoadU32(base, s + 40) + LoadU32(base, a + 24)) & ~3u;
  dwords = LoadU32(base, s + 44) >> 2;
}

// B (dev+12696), IM_LOAD_IMMEDIATE through sub_8298F210 (18.cpp:19104-19160, 120.cpp:20327-20336, 20785-20795):
// [Phys(*(S+872) + *(B+32)), *(S+876) >> 2] with S = B + *(B + 896 + 8·variant), variant = (*(B+872) & 0x20) != 0.
void MicrocodeOfB(const uint8_t* base, uint32_t b, uint32_t& address, uint32_t& dwords) {
  const uint32_t variant = (LoadU32(base, b + 872) & 0x20u) != 0 ? 1u : 0u;
  const uint32_t s = b + LoadU32(base, b + 896 + 8 * variant);
  address = PhysicalAddress(LoadU32(base, s + 872) + LoadU32(base, b + 32)) & ~3u;
  dwords = LoadU32(base, s + 876) >> 2;
}

struct Arena {
  std::vector<std::unique_ptr<uint8_t[]>> chunks;
  size_t chunk = 0;  // chunk being filled
  size_t used = 0;   // bytes used in it
  size_t bytes = 0;  // bytes handed out since the reset
  uint32_t snapshots = 0;

  void Reset() {
    chunk = 0;
    used = 0;
    bytes = 0;
    snapshots = 0;
  }

  // size <= kChunkBytes; the caller has checked the cap.
  void* Allocate(size_t size) {
    used = (used + 7) & ~size_t(7);
    if (chunk < chunks.size() && used + size > kChunkBytes) {
      ++chunk;
      used = 0;
    }
    if (chunk == chunks.size()) chunks.push_back(std::make_unique<uint8_t[]>(kChunkBytes));
    void* out = chunks[chunk].get() + used;
    used += size;
    bytes += size;
    return out;
  }
};

std::mutex g_lock;  // the mirror, the arenas and the sequence
std::array<uint32_t, kMirrorDwords> g_work{};
std::array<bool, kBlocks> g_dirty{};
std::array<const uint32_t*, kBlocks> g_block{};
std::array<Arena, kArenaCount> g_arenas;
uint32_t g_current = 0;
uint64_t g_sequence = 0;
bool g_mirror_initialized = false;

// The hooked draw functions, in the order of the log line.
enum class DrawFunction : uint32_t { k82980B20, k82980210, k8297FD30, k829813F0, kClear, kCount };

// > 0 while Clear (sub_82981ED8) runs on this thread: its hook processes every draw Clear emitted when it returns,
// so the other draw hooks only call the original meanwhile.
thread_local uint32_t g_clear_depth = 0;
// sub_8298C1A0 (ring past its high-water mark) may hand the packets written so far to the GPU: a call during which it
// ran is left as the library wrote it, since the command processor may already be reading those packets.
thread_local uint32_t g_ring_kicks = 0;

std::array<std::atomic<uint64_t>, uint32_t(DrawFunction::kCount)> g_rewritten{};
std::atomic<uint64_t> g_hook_ns{0};
std::atomic<uint64_t> g_hook_calls{0};
std::atomic<uint64_t> g_mirror_ns{0};
std::atomic<uint64_t> g_mirror_calls{0};
// ponytail: diagnostic phase split of OnDraw, only filled with gow2_native_frontend_timing.
enum Phase { kPhaseRead, kPhaseState, kPhasePlan, kPhaseAlloc, kPhaseStore, kPhaseCount };
std::array<std::atomic<uint64_t>, kPhaseCount> g_phase_ns{};

bool Timing() {
  static const bool timing = REXCVAR_GET(gow2_native_frontend_timing);
  return timing;
}

uint64_t NowNs() {
  return uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(
                      std::chrono::steady_clock::now().time_since_epoch())
                      .count());
}

struct PhaseClock {
  bool on = false;
  uint64_t last = 0;
  void Start();
  void Mark(Phase phase);
};

template <class F>
void Timed(std::atomic<uint64_t>& total_ns, std::atomic<uint64_t>& calls, F&& work) {
  if (!Timing()) {
    work();
    return;
  }
  const uint64_t start = NowNs();
  work();
  total_ns.fetch_add(NowNs() - start, std::memory_order_relaxed);
  calls.fetch_add(1, std::memory_order_relaxed);
}
void PhaseClock::Start() {
  on = Timing();
  if (on) last = NowNs();
}

void PhaseClock::Mark(Phase phase) {
  if (!on) return;
  const uint64_t now = NowNs();
  g_phase_ns[phase].fetch_add(now - last, std::memory_order_relaxed);
  last = now;
}

std::atomic<uint64_t> g_unsupported{0};
std::atomic<uint64_t> g_short_draw{0};
std::atomic<uint64_t> g_not_inline{0};
std::atomic<uint64_t> g_ring_moved{0};
std::atomic<uint64_t> g_arena_full{0};
std::atomic<uint64_t> g_suppressed_packets{0};
std::atomic<uint64_t> g_kept_packets{0};
std::atomic<uint64_t> g_aborted{0};
std::atomic<uint64_t> g_segments_kept{0};
uint32_t g_frames = 0;

void InitializeMirrorLocked() {
  if (g_mirror_initialized) return;
  g_mirror_initialized = true;
  g_dirty.fill(true);
  g_block.fill(nullptr);
}

void WriteMirror(uint32_t index, uint32_t value) {
  if (index >= kMirrorDwords) return;
  g_work[index] = value;
  g_dirty[index / kBlockDwords] = true;
}

// Same walk as MirrorLoadAluConstants in tools/native/native_probe.cpp. sub_8298F378(r3 dev, r4 desc, r5 data)
// (22.cpp:20511-20693): header at desc + *(desc+20) (0 = nothing emitted); records {u16 start, u16 count, u32 offset}
// from header+20 to header+20+*(header+16), stopping at count 0; count dwords from offset + data go to register
// 0x4000 + start*4. The caller holds g_lock.
void MirrorLoadAluConstants(const uint8_t* base, uint32_t desc, uint32_t data) {
  const uint32_t header_offset = LoadU32(base, desc + 20);
  if (header_offset == 0) return;
  const uint32_t header = desc + header_offset;
  uint32_t record = header + 20;
  const uint32_t end = record + LoadU32(base, header + 16);
  for (uint32_t guard = 0; record < end && guard < 4096; ++guard, record += 8) {
    const uint32_t start_count = LoadU32(base, record);
    const uint32_t start = start_count >> 16;
    const uint32_t count = start_count & 0xFFFFu;
    if (count == 0) break;
    const uint32_t source = LoadU32(base, record + 4) + data;
    for (uint32_t i = 0; i < count && start * 4 + i < kMirrorDwords; ++i) {
      WriteMirror(start * 4 + i, LoadU32(base, source + 4 * i));
    }
  }
}

// Same walk as MirrorFlushAluShadow in tools/native/native_probe.cpp. sub_8298E5B8(r3 dev, r4 mask, r5 register base
// 0x4000/0x4400, r6 shadow) (72.cpp:19964-20173): from bit 63 down, each run of n set bits after z clear bits copies
// n*16 dwords from shadow + 64*group bytes to register r5 + 16*group. The caller holds g_lock.
void MirrorFlushAluShadow(const uint8_t* base, uint64_t mask, uint32_t register_base, uint32_t shadow) {
  if (register_base < 0x4000u) return;
  const uint32_t offset = register_base - 0x4000u;
  uint32_t group = 0;
  while (mask != 0) {
    const uint32_t gap = uint32_t(__builtin_clzll(mask));
    mask <<= gap;  // gap < 64 since mask != 0
    group += gap;
    const uint32_t groups = ~mask == 0 ? 64u : uint32_t(__builtin_clzll(~mask));
    for (uint32_t g = 0; g < groups; ++g) {
      for (uint32_t i = 0; i < kBlockDwords; ++i) {
        WriteMirror(offset + 16 * (group + g) + i, LoadU32(base, shadow + 64 * (group + g) + 4 * i));
      }
    }
    group += groups;
    if (groups >= 64) break;
    mask <<= groups;
  }
}

// Copies the dirty blocks into the current arena and allocates the snapshot; nullptr when the arena is full.
// The caller holds g_lock.
NativeDrawSnapshot* AllocateSnapshotLocked() {
  InitializeMirrorLocked();
  Arena& arena = g_arenas[g_current];
  size_t dirty = 0;
  for (bool d : g_dirty) dirty += d ? 1 : 0;
  const size_t need = sizeof(NativeDrawSnapshot) + dirty * kBlockBytes + 8 * (dirty + 1);
  if (arena.snapshots >= kMaxSnapshotsPerArena || arena.bytes + need > kArenaCapBytes) return nullptr;
  for (uint32_t b = 0; b < kBlocks; ++b) {
    if (!g_dirty[b]) continue;
    auto* copy = static_cast<uint32_t*>(arena.Allocate(kBlockBytes));
    std::memcpy(copy, &g_work[b * kBlockDwords], kBlockBytes);
    g_block[b] = copy;
    g_dirty[b] = false;
  }
  ++arena.snapshots;
  return static_cast<NativeDrawSnapshot*>(arena.Allocate(sizeof(NativeDrawSnapshot)));
}

void ReadDwords(const uint8_t* base, uint32_t address, uint32_t* out, uint32_t count) {
  for (uint32_t i = 0; i < count; ++i) out[i] = LoadU32(base, address + 4 * i);
}

// The ALU part of a fold: register 0x4000 + i goes to mirror dword i and marks its block changed, so the snapshot
// allocated next copies it. The caller holds g_lock.
void FoldAluWritesLocked(std::span<const RegisterWrite> writes) {
  for (const RegisterWrite& w : writes) {
    if (w.reg >= 0x4000 && w.reg < 0x4000 + kMirrorDwords) WriteMirror(w.reg - 0x4000, w.value);
  }
}

// After a draw function returned. The library writes the ring with stwu (pre-increment) and stores the pointer to
// the last dword written at dev+48 (sub_82980B20: 183.cpp:22656-22681, 22817-22818). before is dev+48 at the call,
// so this call's packets are the dwords before + 4 through write. Every DRAW_INDX / DRAW_INDX_2 among them becomes a
// marker, each with the state as of its own segment (the packets since the previous draw); packets after the last
// draw (sub_82980210 and sub_8297FD30 restore state and bin masks, Clear the scissor) stay in place.

// GPU-less spike diagnostic: when the emit counters freeze, sample the guest render thread's stack and
// resolve each frame to its guest function through the codegen mapping table (sorted by host entry, so
// the predecessor is the containing function). dbghelp is loaded at run time like in the crash watch.
#if defined(_WIN32)
void SampleThreadStackBb(uint32_t tid, const char* label) {
  if (!tid) return;
  using PFN_StackWalk64 = BOOL(WINAPI*)(DWORD, HANDLE, HANDLE, LPSTACKFRAME64, PCONTEXT,
                                         PREAD_PROCESS_MEMORY_ROUTINE64,
                                         PFUNCTION_TABLE_ACCESS_ROUTINE64, PGET_MODULE_BASE_ROUTINE64,
                                         PTRANSLATE_ADDRESS_ROUTINE64);
  using PFN_SymFunctionTableAccess64 = PVOID(WINAPI*)(HANDLE, DWORD64);
  using PFN_SymGetModuleBase64 = DWORD64(WINAPI*)(HANDLE, DWORD64);
  using PFN_SymInitialize = BOOL(WINAPI*)(HANDLE, PCSTR, BOOL);
  static HMODULE dbghelp = LoadLibraryA("dbghelp.dll");
  if (!dbghelp) return;
  auto sym_initialize = reinterpret_cast<PFN_SymInitialize>(GetProcAddress(dbghelp, "SymInitialize"));
  auto stack_walk = reinterpret_cast<PFN_StackWalk64>(GetProcAddress(dbghelp, "StackWalk64"));
  auto sym_function_table = reinterpret_cast<PFN_SymFunctionTableAccess64>(
      GetProcAddress(dbghelp, "SymFunctionTableAccess64"));
  auto sym_module_base =
      reinterpret_cast<PFN_SymGetModuleBase64>(GetProcAddress(dbghelp, "SymGetModuleBase64"));
  if (!stack_walk || !sym_function_table || !sym_module_base) return;
  HANDLE process = GetCurrentProcess();
  if (sym_initialize) sym_initialize(process, nullptr, FALSE);
  static const std::vector<const PPCFuncMapping*> sorted = [] {
    std::vector<const PPCFuncMapping*> entries;
    for (const PPCFuncMapping* m = PPCFuncMappings; m->host; ++m) entries.push_back(m);
    std::sort(entries.begin(), entries.end(),
              [](const PPCFuncMapping* a, const PPCFuncMapping* b) { return a->host < b->host; });
    return entries;
  }();

  HANDLE thread = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE,
                             tid);
  if (!thread) {
    REXLOG_INFO("GPULESS spike: stack sample open thread failed ({})", GetLastError());
    return;
  }
  if (SuspendThread(thread) == static_cast<DWORD>(-1)) {
    REXLOG_INFO("GPULESS spike: stack sample suspend failed ({})", GetLastError());
    CloseHandle(thread);
    return;
  }
  CONTEXT context{};
  context.ContextFlags = CONTEXT_FULL;
  if (!GetThreadContext(thread, &context)) {
    REXLOG_INFO("GPULESS spike: stack sample context failed ({})", GetLastError());
    ResumeThread(thread);
    CloseHandle(thread);
    return;
  }
  REXLOG_INFO("GPULESS spike: stack sample [{}] rip={:016X} rsp={:016X}", label, context.Rip, context.Rsp);
  STACKFRAME64 frame{};
  frame.AddrPC.Mode = AddrModeFlat;
  frame.AddrPC.Offset = context.Rip;
  frame.AddrStack.Mode = AddrModeFlat;
  frame.AddrStack.Offset = context.Rsp;
  frame.AddrFrame.Mode = AddrModeFlat;
  frame.AddrFrame.Offset = context.Rbp;
  for (int i = 0; i < 24; ++i) {
    if (!stack_walk(IMAGE_FILE_MACHINE_AMD64, process, thread, &frame, &context, nullptr,
                    sym_function_table, sym_module_base, nullptr)) {
      break;
    }
    const uint64_t addr = frame.AddrPC.Offset;
    if (!addr) break;
    size_t guest = 0;
    for (const PPCFuncMapping* m : sorted) {
      if (reinterpret_cast<uint64_t>(m->host) <= addr) {
        guest = m->guest;
      } else {
        break;
      }
    }
    REXLOG_INFO("GPULESS spike: [{}] frame {} host={:016X} guest={:08X}", label, i, addr, guest);
  }
  ResumeThread(thread);
  CloseHandle(thread);
}

void SampleRenderStackBb() {
  SampleThreadStackBb(g_spike_render_thread.load(std::memory_order_relaxed), "render");
}

void SampleAllThreadsBb() {
  HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
  if (snapshot == INVALID_HANDLE_VALUE) return;
  THREADENTRY32 entry{};
  entry.dwSize = sizeof(entry);
  const uint32_t self = GetCurrentProcessId();
  int sampled = 0;
  if (Thread32First(snapshot, &entry)) {
    do {
      if (entry.th32OwnerProcessID == self && entry.th32ThreadID != GetCurrentThreadId() &&
          sampled < 12) {
        char label[32];
        std::snprintf(label, sizeof(label), "tid-%u", entry.th32ThreadID);
        SampleThreadStackBb(entry.th32ThreadID, label);
        ++sampled;
      }
    } while (Thread32Next(snapshot, &entry));
  }
  CloseHandle(snapshot);
}

#else
void SampleRenderStackBb() {}
void SampleAllThreadsBb() {}
#endif

void OnDrawUntimed(uint8_t* base, uint32_t device, uint32_t before, DrawFunction function, bool shaders,
                   uint32_t after_offset) {
#if defined(_WIN32)
  g_spike_render_thread.store(GetCurrentThreadId(), std::memory_order_relaxed);
#endif
  const uint32_t write = LoadU32(base, device + after_offset);
  if (write == before) return;  // nothing emitted (Clear with no flags left)
  // GPU-less direct mode: remember the device for the late gate application in the B2C8 hook.
  g_direct_last_device.store(device, std::memory_order_relaxed);
  // write < before: the ring wrapped (sub_8298C1A0) during the call.
  if (write < before || (write - before) / 4 > kMaxSuppressDwords + 64) {
    g_ring_moved.fetch_add(1, std::memory_order_relaxed);
    return;
  }
  PhaseClock clock;
  clock.Start();
  const uint32_t start = before + 4;
  thread_local std::vector<uint32_t> emitted;
  emitted.resize((write - before) / 4);
  ReadDwords(base, start, emitted.data(), uint32_t(emitted.size()));
  thread_local AllDraws all;
  FindAllDraws(emitted, all);
  if (!all.walk_ok || all.draws.empty()) {
    g_not_inline.fetch_add(1, std::memory_order_relaxed);
    return;
  }
  if (all.other_draws) {
    g_unsupported.fetch_add(1, std::memory_order_relaxed);
    return;
  }

  clock.Mark(kPhaseRead);
  // The running register state: the shadows at the end of the call (the current fill), then each segment's writes in
  // ring order (sub_829813F0 and Clear write the ring without touching the shadows).
  thread_local NativeDrawSnapshot state;
  std::memset(&state, 0, sizeof(state));
  state.magic = kSnapshotMagic;
  state.size = uint32_t(sizeof(NativeDrawSnapshot));
  ReadDwords(base, device + kDevSurf, state.surf, 6);
  ReadDwords(base, device + kDevProg, state.prog, 2);
  ReadDwords(base, device + kDevRs, state.rs, 12);
  ReadDwords(base, device + kDevVp, state.vp, 21);
  state.scissor[0] = LoadU32(base, device + kDevScissorTl);
  state.scissor[1] = LoadU32(base, device + kDevScissorBr);
  ReadDwords(base, device + kDevFetch, state.fetch, 192);
  state.window_offset = 0;
  ReadDwords(base, device + kDevG2280, state.g2280, 21);
  ReadDwords(base, device + kDevG2300, state.g2300, 38);
  ReadDwords(base, device + kDevG2380, state.g2380, 8);
  ReadDwords(base, device + kDevG2388, state.g2388, 24);
  ReadDwords(base, device + kDevBoolConsts, state.bool_consts, 40);
  if (shaders) {
    if (const uint32_t b = LoadU32(base, device + kDevShaderB); b != 0) {
      MicrocodeOfB(base, b, state.vs_address, state.vs_dwords);
    }
    if (const uint32_t a = LoadU32(base, device + kDevShaderA); a != 0) {
      MicrocodeOfA(base, a, state.ps_address, state.ps_dwords);
    }
    state.flags |= kSnapshotFlagShaders;
  }

  clock.Mark(kPhaseState);
  const bool suppress = Suppress();
  static const SuppressPlan kNoPlan{};  // without suppression only draws of kMarkerDwords or more get a marker
  thread_local SuppressPlan plan;
  thread_local std::vector<uint32_t> compacted;
  for (size_t k = 0; k < all.draws.size(); ++k) {
    const DrawPacket& draw = all.draws[k];
    // S2b+c: plan the NOPs before touching the ring; nothing is written unless the snapshot exists.
    const std::span<const uint32_t> region = PlanSegment(emitted, all, k, shaders, plan);
    if (!plan.ok) {
      // The region is over kMaxSuppressDwords: the state cannot follow it, leave this draw and the rest alone.
      g_aborted.fetch_add(1, std::memory_order_relaxed);
      return;
    }
    FoldRegisterWrites(plan.writes, state);
    const uint32_t header = start + 4 * uint32_t(draw.index);
    const uint32_t draw_dwords = draw.payload + 1;

    // With suppression the segment is compacted (kept packets first, one marker over the rest), so a short draw gets a
    // marker even when a kept packet sits right before it; without it only a draw of kMarkerDwords or more can be
    // rewritten in place.
    const std::span<const uint32_t> segment_and_draw =
        std::span<const uint32_t>(emitted).subspan(size_t(region.data() - emitted.data()), region.size() + draw_dwords);
    std::optional<size_t> span_start;
    size_t compact_marker = 0;
    if (draw.payload > kMaxDrawPayload) {
      g_unsupported.fetch_add(1, std::memory_order_relaxed);
    } else if (suppress) {
      if (CompactSegment(segment_and_draw, plan, draw_dwords, compacted, &compact_marker)) span_start = 0;
      if (!span_start) g_short_draw.fetch_add(1, std::memory_order_relaxed);
    } else {
      span_start = MarkerSpanStart(region, kNoPlan, draw_dwords);
      if (span_start && region.size() - *span_start + draw_dwords > kMaxSuppressDwords) span_start.reset();
      if (!span_start) g_short_draw.fetch_add(1, std::memory_order_relaxed);
    }

    clock.Mark(kPhasePlan);
    NativeDrawSnapshot* snapshot = nullptr;
    {
      std::lock_guard<std::mutex> hold(g_lock);
      // The segment's ALU writes go into the mirror before its blocks are copied, kept segment or not.
      FoldAluWritesLocked(plan.writes);
      if (span_start) {
        snapshot = AllocateSnapshotLocked();
        if (snapshot == nullptr) {
          g_arena_full.fetch_add(1, std::memory_order_relaxed);
        } else {
          std::memcpy(snapshot, &state, sizeof(NativeDrawSnapshot));
          snapshot->sequence = ++g_sequence;
          for (uint32_t b = 0; b < kBlocks; ++b) snapshot->alu[b] = g_block[b];
        }
      }
    }
    if (snapshot == nullptr) {
      // No marker: the segment's packets and the draw stay as the library wrote them.
      g_segments_kept.fetch_add(1, std::memory_order_relaxed);
      continue;
    }
    clock.Mark(kPhaseAlloc);
    std::memset(snapshot->draw_words, 0, sizeof(snapshot->draw_words));
    ReadDwords(base, header + 4, snapshot->draw_words, draw.payload);
    snapshot->draw_opcode = draw.opcode;
    snapshot->draw_word_count = draw.payload;

    // GPU-less direct mode: hand this finalized snapshot to the command processor queue (SDK 0120).
    // The ring marker below still gets written and simply never submitted while the gate is on; the
    // queue copy is the draw the direct executor issues on the CP thread. (Pushing the thread_local
    // template earlier in this call would send opcode 0 - the per-draw fields are only set here.)
    if (REXCVAR_GET(gow2_direct_draws) && g_direct_gate_applied.load(std::memory_order_relaxed)) {
      ResolveDirectExports();
      if (g_direct_queue_snapshot && !g_direct_queue_snapshot(snapshot, uint32_t(sizeof(NativeDrawSnapshot)))) {
        static std::atomic<bool> warned{false};
        if (!warned.exchange(true)) REXLOG_WARN("GPULESS direct: snapshot queue rejected a capture");
      }
    }

    const uint32_t segment = header - 4 * uint32_t(region.size());
    const uint64_t pointer = uint64_t(reinterpret_cast<uintptr_t>(snapshot));
    if (suppress) {
      // The compacted segment: the kept packets, then the marker's payload, then its header, so the NOP header never
      // sits over stale words.
      compacted[compact_marker + 2] = uint32_t(pointer);
      compacted[compact_marker + 3] = uint32_t(pointer >> 32);
      for (size_t i = 0; i < compacted.size(); ++i) {
        if (i != compact_marker) StoreU32(base, segment + 4 * uint32_t(i), compacted[i]);
      }
      StoreU32(base, segment + 4 * uint32_t(compact_marker), compacted[compact_marker]);
      snapshot->flags |= kSnapshotFlagSuppressed;
      g_suppressed_packets.fetch_add(plan.nops.size(), std::memory_order_relaxed);
      g_kept_packets.fetch_add(plan.kept, std::memory_order_relaxed);
      g_rewritten[uint32_t(function)].fetch_add(1, std::memory_order_relaxed);
      clock.Mark(kPhaseStore);
      continue;
    }

    // One NOP over the draw packet, rewritten in place.
    const uint32_t marker = segment + 4 * uint32_t(*span_start);
    const uint32_t span_dwords = (header - marker) / 4 + draw_dwords;
    StoreU32(base, marker, NopHeaderForSpan(span_dwords));
    StoreU32(base, marker + 4, kPacketMagic);
    StoreU32(base, marker + 8, uint32_t(pointer));
    StoreU32(base, marker + 12, uint32_t(pointer >> 32));
    for (uint32_t i = 4; i < span_dwords; ++i) StoreU32(base, marker + 4 * i, 0);
    g_rewritten[uint32_t(function)].fetch_add(1, std::memory_order_relaxed);
  }
}

void OnDraw(uint8_t* base, uint32_t device, uint32_t before, DrawFunction function, bool shaders, uint32_t after_offset) {
  Timed(g_hook_ns, g_hook_calls, [&] { OnDrawUntimed(base, device, before, function, shaders, after_offset); });
}

void LogTiming() {
  const uint64_t hook_calls = g_hook_calls.exchange(0, std::memory_order_relaxed);
  const uint64_t hook_ns = g_hook_ns.exchange(0, std::memory_order_relaxed);
  const uint64_t mirror_calls = g_mirror_calls.exchange(0, std::memory_order_relaxed);
  const uint64_t mirror_ns = g_mirror_ns.exchange(0, std::memory_order_relaxed);
  if (hook_calls == 0) return;
  std::array<uint64_t, kPhaseCount> phase{};
  for (uint32_t i = 0; i < kPhaseCount; ++i) phase[i] = g_phase_ns[i].exchange(0, std::memory_order_relaxed);
  REXLOG_INFO("NATIVEFRONT game phases us/call: read {:.2f} state {:.2f} plan {:.2f} alloc {:.2f} store {:.2f}",
              phase[kPhaseRead] / 1e3 / hook_calls, phase[kPhaseState] / 1e3 / hook_calls,
              phase[kPhasePlan] / 1e3 / hook_calls, phase[kPhaseAlloc] / 1e3 / hook_calls,
              phase[kPhaseStore] / 1e3 / hook_calls);
  REXLOG_INFO("NATIVEFRONT game timing: hook {:.3f} ms/frame ({} calls, {:.2f} us each) mirror {:.3f} ms/frame ({} "
              "calls, {:.2f} us each)",
              hook_ns / 1e6 / kFramesPerReport, hook_calls, hook_ns / 1e3 / hook_calls,
              mirror_ns / 1e6 / kFramesPerReport, mirror_calls, mirror_calls ? mirror_ns / 1e3 / mirror_calls : 0.0);
}

void OnEngineTick(const PPCContext&, uint8_t*) {
  if (!Enabled()) return;
  {
    std::lock_guard<std::mutex> hold(g_lock);
    InitializeMirrorLocked();
    g_current = (g_current + 1) % kArenaCount;
    g_arenas[g_current].Reset();
    // Blocks may point into the arena just reset: copy every block again on the next snapshot.
    g_dirty.fill(true);
  }
  if (++g_frames % kFramesPerReport != 0) return;
  size_t arena_bytes = 0;
  {
    std::lock_guard<std::mutex> hold(g_lock);
    for (const Arena& arena : g_arenas) arena_bytes += arena.chunks.size() * kChunkBytes;
  }
  std::array<uint64_t, uint32_t(DrawFunction::kCount)> rewritten{};
  for (uint32_t f = 0; f < rewritten.size(); ++f) rewritten[f] = g_rewritten[f].exchange(0, std::memory_order_relaxed);
  REXLOG_INFO("NATIVEFRONT game rewritten {} (82980B20 {} 82980210 {} 8297FD30 {} 829813F0 {} clear {}) not_inline {} "
              "ring_moved {} unsupported {} short_draw {} arena_kb {} suppressed_packets {} kept_packets {} aborted {} "
              "segments_kept {}",
              rewritten[0] + rewritten[1] + rewritten[2] + rewritten[3] + rewritten[4], rewritten[0], rewritten[1],
              rewritten[2], rewritten[3], rewritten[4], g_not_inline.exchange(0, std::memory_order_relaxed),
              g_ring_moved.exchange(0, std::memory_order_relaxed),
              g_unsupported.exchange(0, std::memory_order_relaxed),
              g_short_draw.exchange(0, std::memory_order_relaxed), arena_bytes / 1024,
              g_suppressed_packets.exchange(0, std::memory_order_relaxed),
              g_kept_packets.exchange(0, std::memory_order_relaxed),
              g_aborted.exchange(0, std::memory_order_relaxed),
              g_segments_kept.exchange(0, std::memory_order_relaxed));
  const uint64_t full = g_arena_full.exchange(0, std::memory_order_relaxed);
  if (full != 0) REXLOG_INFO("NATIVEFRONT game arena_full {}", full);
  LogTiming();
}

[[maybe_unused]] const bool kTickRegistered = (rex::glue::AddEngineTickListener(&OnEngineTick), true);

}  // namespace
}  // namespace rex::glue::native_frontend

// LOAD_ALU_CONSTANT emitter.
REX_EXTERN(__imp__sub_8298F378);
REX_HOOK_RAW(sub_8298F378) {
  if (!rex::glue::native_frontend::Enabled()) {
    __imp__sub_8298F378(ctx, base);
    return;
  }
  const uint32_t desc = ctx.r4.u32;
  const uint32_t data = ctx.r5.u32;
  __imp__sub_8298F378(ctx, base);
  rex::glue::native_frontend::Timed(rex::glue::native_frontend::g_mirror_ns, rex::glue::native_frontend::g_mirror_calls, [&] {
    std::lock_guard<std::mutex> hold(rex::glue::native_frontend::g_lock);
    rex::glue::native_frontend::MirrorLoadAluConstants(base, desc, data);
  });
}

// ALU constant shadow flush.
REX_EXTERN(__imp__sub_8298E5B8);
REX_HOOK_RAW(sub_8298E5B8) {
  if (!rex::glue::native_frontend::Enabled()) {
    __imp__sub_8298E5B8(ctx, base);
    return;
  }
  const uint64_t mask = ctx.r4.u64;
  const uint32_t register_base = ctx.r5.u32;
  const uint32_t shadow = ctx.r6.u32;
  __imp__sub_8298E5B8(ctx, base);
  rex::glue::native_frontend::Timed(rex::glue::native_frontend::g_mirror_ns, rex::glue::native_frontend::g_mirror_calls, [&] {
    std::lock_guard<std::mutex> hold(rex::glue::native_frontend::g_lock);
    rex::glue::native_frontend::MirrorFlushAluShadow(base, mask, register_base, shadow);
  });
}

// The four draw functions; all take the device in r3 (mr r31,r3: 183.cpp for sub_82980B20, 1.cpp:18869 for
// sub_82980210, 78.cpp:19922 for sub_8297FD30, 57.cpp:20245 for sub_829813F0). The first three flush through
// sub_8298F600, so shaders A/B are the bound ones; sub_829813F0 never calls it (tools/native/S1D_FINDINGS.md).
#define GOW2_NATIVE_FRONTEND_DRAW_HOOK(name, function, shaders, after_offset, succeeded)                                  REX_EXTERN(__imp__##name);                                                                                       REX_HOOK_RAW(name) {                                                                                               if (!rex::glue::native_frontend::Enabled()) {                                                                      __imp__##name(ctx, base);                                                                                        return;                                                                                                        }                                                                                                                if (rex::glue::native_frontend::g_clear_depth > 0) { __imp__##name(ctx, base); return; } const uint32_t device = ctx.r3.u32;                                                                              const uint32_t before = rex::glue::guest::LoadU32(base, device + rex::glue::native_frontend::kDevWritePointer); const uint32_t kicks = rex::glue::native_frontend::g_ring_kicks; __imp__##name(ctx, base); if (rex::glue::native_frontend::g_ring_kicks != kicks) { rex::glue::native_frontend::g_ring_moved.fetch_add(1, std::memory_order_relaxed); return; } if (succeeded(ctx.r3.u32))                                 rex::glue::native_frontend::OnDraw(base, device, before, rex::glue::native_frontend::DrawFunction::function,                                        shaders, after_offset);                                                           }

GOW2_NATIVE_FRONTEND_DRAW_HOOK(sub_82980B20, k82980B20, true, rex::glue::native_frontend::kDevWritePointer,
                               [](uint32_t) { return true; })  // DrawIndexed
// sub_82980210 returns 0 on success, sub_8297FD30 the vertex pointer; both return 0 (and write dev+48) on failure.
GOW2_NATIVE_FRONTEND_DRAW_HOOK(sub_82980210, k82980210, true, rex::glue::native_frontend::kDevPendingWritePointer,
                               [](uint32_t r3) { return r3 == 0; })
GOW2_NATIVE_FRONTEND_DRAW_HOOK(sub_8297FD30, k8297FD30, true, rex::glue::native_frontend::kDevPendingWritePointer,
                               [](uint32_t r3) { return r3 != 0; })
// sub_829813F0 (Clear's rectangle list) is not hooked: it draws with the constants, viewport and shader Clear writes
// in its own packets, which the device shadows do not hold. Inside Clear its draws are handled by Clear's hook, which
// folds those packets per draw; rectangle draws outside Clear stay on the console path.

#undef GOW2_NATIVE_FRONTEND_DRAW_HOOK

// D3DDevice_ClearF (tools/native/S3_CLEAR_FINDINGS.md): device in r3; it commits dev+48 itself (48.cpp:20930) and has
// no failure return. Its two shaders go out with IM_LOAD_IMMEDIATE and stay (shaders = false). While it runs, the
// draw hooks above only call the original; every draw Clear emitted (sub_829813F0 through sub_82981970 and
// sub_829816E0) is processed here when it returns.
REX_EXTERN(__imp__sub_82981ED8);
REX_HOOK_RAW(sub_82981ED8) {
  if (!rex::glue::native_frontend::Enabled()) {
    __imp__sub_82981ED8(ctx, base);
    return;
  }
  const uint32_t device = ctx.r3.u32;
  const uint32_t before = rex::glue::guest::LoadU32(base, device + rex::glue::native_frontend::kDevWritePointer);
  const uint32_t kicks = rex::glue::native_frontend::g_ring_kicks;
  ++rex::glue::native_frontend::g_clear_depth;
  __imp__sub_82981ED8(ctx, base);
  if (--rex::glue::native_frontend::g_clear_depth > 0) return;
  if (rex::glue::native_frontend::g_ring_kicks != kicks) {
    rex::glue::native_frontend::g_ring_moved.fetch_add(1, std::memory_order_relaxed);
    return;
  }
  rex::glue::native_frontend::OnDraw(base, device, before, rex::glue::native_frontend::DrawFunction::kClear, false,
                                     rex::glue::native_frontend::kDevWritePointer);
}

// Ring space check and segment kick-off; counted so the hooks above can tell a kick happened during their call.
REX_EXTERN(__imp__sub_8298C1A0);
REX_HOOK_RAW(sub_8298C1A0) {
  ++rex::glue::native_frontend::g_ring_kicks;
  const uint32_t spike_device = ctx.r3.u32;  // the original returns dev+48 in r3 on some paths
  __imp__sub_8298C1A0(ctx, base);
  // GPU-less direct mode: no ring recycling here. An earlier spike reset the write pointers to the ring
  // base when this check ran, but that corrupts a batch the command processor is still executing if the
  // gate engages while submits are in flight; the fence flush in the B2C8 hook is what actually lets
  // the guest continue (diagnosed 2026-12-15, docs/NATIVE_RENDERER_GPULESS_STUDY.md).
}

// GPU-less spike, part 2 (docs/NATIVE_RENDERER_GPULESS_STUDY.md): with the spike mask on, the submit
// gate (device+10940 bit 0x80) stops kick-off, and this wait must also complete at once or the guest
// blocks on its first fence - pretending completion here is what squarehole360's fence bridge does
// with the serial table. Spike only; never without the mask.
REX_EXTERN(__imp__sub_8298C2A0);
REX_HOOK_RAW(sub_8298C2A0) {
  static std::atomic<uint64_t> calls{0};
  const uint64_t n = calls.fetch_add(1, std::memory_order_relaxed);
  rex::glue::native_frontend::g_spike_calls_c2a0.store(n + 1, std::memory_order_relaxed);
  if (REXCVAR_GET(gow2_direct_draws)) {
    if (n < 5 || n % 10000 == 0) {
      REXLOG_INFO("GPULESS spike: wait sub_8298C2A0 call {} skipped (r3={:08X} r4={} r5={} r6={})", n,
                  ctx.r3.u32, ctx.r4.u32, ctx.r5.u32, ctx.r6.u32);
    }
    return;
  }
  __imp__sub_8298C2A0(ctx, base);
}

// GPU-less spike diagnostics: count calls into the ring-emit helpers and the swap, so a hang after the
// mask shows whether the guest spins calling one of them or blocks inside a call nobody counts here.
#define GOW2_SPIKE_COUNT_HOOK(name, counter) \
  REX_EXTERN(__imp__##name); \
  REX_HOOK_RAW(name) { \
    const uint64_t n = counter.fetch_add(1, std::memory_order_relaxed); \
    static std::atomic<uint64_t> masked_entries{0}; \
    const bool trace = REXCVAR_GET(gow2_direct_draws) && masked_entries.fetch_add(1, std::memory_order_relaxed) < 20; \
    if (trace) REXLOG_INFO("GPULESS spike: enter {} #{}", #name, n + 1); \
    __imp__##name(ctx, base); \
    if (trace) REXLOG_INFO("GPULESS spike: exit {} #{}", #name, n + 1); \
  }
// GPU-less spike, part 4: sub_8298B2C8 is the fence wait B380 calls (polls the completion word at
// *(device+10896)+4 with timed event waits; sampled live inside it 2026-12-15). With the spike mask
// on, completing instantly is the host-side fence bridge: the guest believes the fence landed, the
// same contract squarehole360's fence bridge provides for Gears 3.
REX_EXTERN(__imp__sub_8298B2C8);
REX_HOOK_RAW(sub_8298B2C8) {
  namespace nf = rex::glue::native_frontend;
  static bool was_on = false;
  const bool on = REXCVAR_GET(gow2_direct_draws);
  if (on) {
    nf::ResolveDirectExports();
    if (nf::g_direct_gate_applied.load(std::memory_order_relaxed)) {
      // Gate on: the flush IS the fence (queue drained = draws issued, in order).
      if (nf::g_direct_flush) nf::g_direct_flush();
      was_on = true;
      return;
    }
    __imp__sub_8298B2C8(ctx, base);
    // Engage only on an off->on transition well past boot: engaging from a launch-enabled cvar (or
    // mid-load) deadlocks boot/load waits on completions the ring used to provide (diagnosed
    // 2026-12-15), while engaging in steady gameplay is proven. The real fence just completed, so
    // the CP is idle and no half-executed batch can be stranded.
    if (!was_on && nf::g_direct_ticks.load(std::memory_order_relaxed) > 300 &&
        !nf::g_direct_gate_applied.exchange(true)) {
      REXLOG_INFO("GPULESS direct: CP gate on");
      if (nf::g_direct_set_gate) nf::g_direct_set_gate(1);
      std::thread([] {
        uint64_t last_sum = 0;
        int frozen_snapshots = 0;
        bool sampled = false;
        while (REXCVAR_GET(gow2_direct_draws)) {
          std::this_thread::sleep_for(std::chrono::seconds(2));
          const uint64_t bf40 = nf::g_spike_calls_bf40.load(std::memory_order_relaxed);
          const uint64_t de88 = nf::g_spike_calls_de88.load(std::memory_order_relaxed);
          const uint64_t e2e0 = nf::g_spike_calls_e2e0.load(std::memory_order_relaxed);
          const uint64_t d430 = nf::g_spike_calls_d430.load(std::memory_order_relaxed);
          const uint64_t c2a0 = nf::g_spike_calls_c2a0.load(std::memory_order_relaxed);
          REXLOG_INFO("GPULESS spike counters: BF40={} DE88={} E2E0={} D430={} C2A0={}", bf40, de88, e2e0,
                      d430, c2a0);
          const uint64_t sum = bf40 + de88 + e2e0 + d430 + c2a0;
          frozen_snapshots = (sum == last_sum) ? frozen_snapshots + 1 : 0;
          last_sum = sum;
          if (!sampled && frozen_snapshots >= 2) {
            sampled = true;
            nf::SampleAllThreadsBb();
          }
        }
      }).detach();
    }
    was_on = true;
    return;
  }
  was_on = false;
  __imp__sub_8298B2C8(ctx, base);
}
GOW2_SPIKE_COUNT_HOOK(sub_8298BF40, rex::glue::native_frontend::g_spike_calls_bf40)
GOW2_SPIKE_COUNT_HOOK(sub_8298DE88, rex::glue::native_frontend::g_spike_calls_de88)
GOW2_SPIKE_COUNT_HOOK(sub_8298E2E0, rex::glue::native_frontend::g_spike_calls_e2e0)
REX_EXTERN(__imp__sub_8298D430);
REX_HOOK_RAW(sub_8298D430) {
  rex::glue::native_frontend::g_spike_calls_d430.fetch_add(1, std::memory_order_relaxed);
  __imp__sub_8298D430(ctx, base);
}
#undef GOW2_SPIKE_COUNT_HOOK

#endif  // !defined(GOW2_NATIVE_PROBE_BUILD)
