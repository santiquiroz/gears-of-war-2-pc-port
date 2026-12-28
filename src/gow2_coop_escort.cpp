// gow2 - ReXGlue Recompiled Project
#include "gow2_coop_escort.h"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/ppc.h>

#include "gow2_coop_escort_plan.h"
#include "gow2_coop_tanks.h"
#include "gow2_script_patch_groups.h"
#include "gow2_dev_commands.h"
#include "gow2_dev_guest_calls.h"
#include "gow2_engine_tick.h"
#include "gow2_guest.h"

REXCVAR_DECLARE(bool, gow2_coop_leash);

namespace rex::glue::coop_escort {
namespace {

constexpr uint32_t kActorLocation = 84;
constexpr uint32_t kActorRotation = 96;
constexpr uint32_t kActorFlagsA = 172;
constexpr uint32_t kNoDeleteMask = 0x20000000;
constexpr uint32_t kDeleteMeMask = 0x10000000;
constexpr uint32_t kActorFlagsB = 176;
constexpr uint32_t kCollideWorldMask = 0x20;
constexpr uint32_t kBlockActorsMask = 0x8;
constexpr uint32_t kActorCreationTime = 216;
constexpr uint32_t kPawnNextPawn = 460;
constexpr uint32_t kPawnPri = 796;
constexpr uint32_t kPriPlayerId = 500;
constexpr uint32_t kWorldInfoPawnList = 868;
constexpr uint32_t kVehiclePassengerPri = 1672;
constexpr uint32_t kReaverDefaultHealth = 1956;
constexpr uint32_t kReaverTargetingFov = 1980;
constexpr uint32_t kReaverDefaultFov = 1984;
constexpr uint32_t kReaverOptions = 2388;
constexpr uint32_t kReaverLeadOptionMask = 0x38000000;
constexpr uint32_t kReaverTentacleVelocity = 2416;
constexpr uint32_t kMoveActorFn = 0x824C5B60;
constexpr int kMaxPawns = 4096;
constexpr uint32_t kMoveBlockBytes = 128;
constexpr uint32_t kHitBytes = 76;

struct ScanInfo {
  uint32_t number = 0;
  bool spawned = false;
  uint32_t rider_id = 0;
  float x = 0, y = 0, z = 0;
  int32_t pitch = 0, yaw = 0, roll = 0;
  int32_t health = 0;
  float fov = 0;
  float created = 0;
};

struct State {
  uint32_t lead = 0;
  std::map<uint32_t, int> slots;
  std::map<uint32_t, uint32_t> rider_of;
  std::map<uint32_t, bool> on_rail;
  uint32_t name_index = 0;
  std::chrono::steady_clock::time_point last_name_try{};
  uint32_t move_block = 0;
  bool logged_any = false;
  uint32_t logged_lead = 0;
  size_t logged_n = 0;
  std::set<uint32_t> logged_actors;
};

}  // namespace

float LoadFloat(const uint8_t* base, uint32_t addr) {
  const uint32_t bits = guest::LoadU32(base, addr);
  float out = 0;
  std::memcpy(&out, &bits, sizeof(out));
  return out;
}

void StoreFloat(uint8_t* base, uint32_t addr, float value) {
  uint32_t bits = 0;
  std::memcpy(&bits, &value, sizeof(bits));
  guest::StoreU32(base, addr, bits);
}

State& EscortState() {
  static State state;
  return state;
}

namespace {

void ClearState(bool log_none) {
  State& state = EscortState();
  const bool had = state.logged_any;
  state.lead = 0;
  state.slots.clear();
  state.rider_of.clear();
  state.on_rail.clear();
  state.logged_any = false;
  state.logged_lead = 0;
  state.logged_n = 0;
  state.logged_actors.clear();
  if (log_none && had) REXLOG_INFO("COOPESCORT none");
}

uint32_t ReaverNameIndex(const PPCContext& ctx, uint8_t* base) {
  State& state = EscortState();
  const auto now = std::chrono::steady_clock::now();
  if (state.name_index != 0) return state.name_index;
  if (now - state.last_name_try < std::chrono::seconds(1)) return 0;
  state.last_name_try = now;
  std::optional<uint64_t> name;
  auto make_name = [&] { name = guest_call::MakeName(ctx, base, "Vehicle_RideReaver", false); };
  if (!guest_call::Guarded(make_name)) return 0;
  if (!name.has_value()) return 0;
  state.name_index = uint32_t(*name >> 32);
  return state.name_index;
}

uint32_t RiderOf(const uint8_t* base, uint32_t pawn) {
  uint32_t pri = guest::LoadU32(base, pawn + kPawnPri);
  uint32_t rider = 0;
  if (pri != 0) rider = guest::LoadU32(base, pri + kPriPlayerId);
  if (rider != 0) return rider;
  pri = guest::LoadU32(base, pawn + kVehiclePassengerPri);
  if (pri == 0) return 0;
  return guest::LoadU32(base, pri + kPriPlayerId);
}

void ApplyCopies(uint8_t* base, uint32_t vehicle, uint32_t lead) {
  if (lead == 0) return;
  const uint32_t lead_opts = guest::LoadU32(base, lead + kReaverOptions);
  const uint32_t opts = guest::LoadU32(base, vehicle + kReaverOptions);
  const uint32_t merged = (opts & ~kReaverLeadOptionMask) | (lead_opts & kReaverLeadOptionMask);
  if (merged != opts) guest::StoreU32(base, vehicle + kReaverOptions, merged);
  const uint32_t fov = guest::LoadU32(base, lead + kReaverTargetingFov);
  if (guest::LoadU32(base, vehicle + kReaverTargetingFov) != fov) {
    guest::StoreU32(base, vehicle + kReaverTargetingFov, fov);
  }
  const uint32_t dfov = guest::LoadU32(base, lead + kReaverDefaultFov);
  if (guest::LoadU32(base, vehicle + kReaverDefaultFov) != dfov) {
    guest::StoreU32(base, vehicle + kReaverDefaultFov, dfov);
  }
  const uint32_t health = guest::LoadU32(base, lead + kReaverDefaultHealth);
  if (guest::LoadU32(base, vehicle + kReaverDefaultHealth) != health) {
    guest::StoreU32(base, vehicle + kReaverDefaultHealth, health);
  }
  for (uint32_t i = 0; i < 3; ++i) {
    const uint32_t bits = guest::LoadU32(base, lead + kReaverTentacleVelocity + 4 * i);
    if (guest::LoadU32(base, vehicle + kReaverTentacleVelocity + 4 * i) != bits) {
      guest::StoreU32(base, vehicle + kReaverTentacleVelocity + 4 * i, bits);
    }
  }
}

void MakeSafe(uint8_t* base, uint32_t vehicle, uint32_t lead) {
  const uint32_t flags_a = guest::LoadU32(base, vehicle + kActorFlagsA);
  if ((flags_a & kNoDeleteMask) != 0) {
    guest::StoreU32(base, vehicle + kActorFlagsA, flags_a & ~kNoDeleteMask);
  }
  const uint32_t flags_b = guest::LoadU32(base, vehicle + kActorFlagsB);
  const uint32_t cleared = flags_b & ~(kCollideWorldMask | kBlockActorsMask);
  if (cleared != flags_b) guest::StoreU32(base, vehicle + kActorFlagsB, cleared);
  ApplyCopies(base, vehicle, lead);
}

uint32_t AlignedMoveBlock(const PPCContext& ctx, uint8_t* base) {
  State& state = EscortState();
  if (state.move_block == 0) {
    auto allocate = [&] { state.move_block = guest_call::Malloc(ctx, base, kMoveBlockBytes); };
    if (!guest_call::Guarded(allocate)) return 0;
  }
  if (state.move_block == 0) return 0;
  return (state.move_block + 15) & ~15u;
}

void FillMoveBlock(uint8_t* base, uint32_t block, const Vec3& step, int32_t pitch, int32_t yaw,
                   int32_t roll) {
  const uint32_t rot = block + 12;
  const uint32_t hit = block + 24;
  StoreFloat(base, block, step.x);
  StoreFloat(base, block + 4, step.y);
  StoreFloat(base, block + 8, step.z);
  guest::StoreU32(base, rot, uint32_t(pitch));
  guest::StoreU32(base, rot + 4, uint32_t(yaw));
  guest::StoreU32(base, rot + 8, uint32_t(roll));
  for (uint32_t i = 0; i < kHitBytes; i += 4) guest::StoreU32(base, hit + i, 0);
  StoreFloat(base, hit + 32, 1.0f);
  guest::StoreU32(base, hit + 36, 0xFFFFFFFF);
  guest::StoreU32(base, hit + 68, 0xFFFFFFFF);
}

std::string GuardedObjectName(uint8_t* base, uint32_t object) {
  std::string out = "?";
  auto read = [&] { out = dev_commands::ObjectName(base, dev_commands::kGameGlobals, object); };
  if (!guest_call::Guarded(read)) return "?";
  return out;
}

void LogAdopted(uint8_t* base, const std::map<uint32_t, ScanInfo>& infos) {
  State& state = EscortState();
  for (const auto& [actor, slot] : state.slots) {
    if (state.logged_actors.count(actor) != 0) continue;
    const auto it = infos.find(actor);
    if (it == infos.end()) continue;
    int32_t health = 0;
    float fov = 0;
    auto read = [&] {
      health = int32_t(guest::LoadU32(base, actor + kReaverDefaultHealth));
      fov = LoadFloat(base, actor + kReaverTargetingFov);
    };
    if (!guest_call::Guarded(read)) continue;
    REXLOG_INFO("COOPESCORT {} slot {} health {} fov {} created {}", GuardedObjectName(base, actor),
                slot, health, fov, it->second.created);
  }
  state.logged_actors.clear();
  for (const auto& [actor, slot] : state.slots) state.logged_actors.insert(actor);
}

void LogSet(uint8_t* base) {
  State& state = EscortState();
  const size_t n = state.slots.size();
  if (state.lead == state.logged_lead && n == state.logged_n) return;
  state.logged_lead = state.lead;
  state.logged_n = n;
  if (n == 0) {
    if (state.logged_any) REXLOG_INFO("COOPESCORT none");
    state.logged_any = false;
    return;
  }
  state.logged_any = true;
  REXLOG_INFO("COOPESCORT {} escort(s) follow {}", n, GuardedObjectName(base, state.lead));
}

ScanInfo ReadReaverInfo(const uint8_t* base, uint32_t pawn) {
  ScanInfo info;
  info.number = guest::LoadU32(base, pawn + dev_commands::layout::kObjNumber);
  info.created = LoadFloat(base, pawn + kActorCreationTime);
  info.spawned = info.created != 0;
  info.rider_id = RiderOf(base, pawn);
  info.x = LoadFloat(base, pawn + kActorLocation);
  info.y = LoadFloat(base, pawn + kActorLocation + 4);
  info.z = LoadFloat(base, pawn + kActorLocation + 8);
  info.pitch = int32_t(guest::LoadU32(base, pawn + kActorRotation));
  info.yaw = int32_t(guest::LoadU32(base, pawn + kActorRotation + 4));
  info.roll = int32_t(guest::LoadU32(base, pawn + kActorRotation + 8));
  info.health = int32_t(guest::LoadU32(base, pawn + kReaverDefaultHealth));
  info.fov = LoadFloat(base, pawn + kReaverTargetingFov);
  return info;
}

bool IsLiveReaver(const uint8_t* base, uint32_t pawn, uint32_t name_index) {
  const uint32_t cls = guest::LoadU32(base, pawn + dev_commands::layout::kObjClass);
  if (cls == 0) return false;
  if (guest::LoadU32(base, cls + dev_commands::layout::kObjName) != name_index) return false;
  return (guest::LoadU32(base, pawn + kActorFlagsA) & kDeleteMeMask) == 0;
}

bool ScanReavers(uint8_t* base, uint32_t name_index, uint32_t* world,
                  std::vector<ReaverSeen>* seen, std::map<uint32_t, ScanInfo>* infos) {
  auto scan = [&] {
    *world = guest::LoadU32(base, dev_commands::kGameGlobals.world);
    if (name_index == 0 || *world == 0) return;
    const uint32_t world_info = dev_commands::WorldInfoOf(base, dev_commands::kGameGlobals);
    if (world_info == 0) return;
    uint32_t pawn = guest::LoadU32(base, world_info + kWorldInfoPawnList);
    for (int i = 0; i < kMaxPawns && pawn != 0; ++i) {
      const uint32_t next = guest::LoadU32(base, pawn + kPawnNextPawn);
      if (IsLiveReaver(base, pawn, name_index)) {
        const ScanInfo info = ReadReaverInfo(base, pawn);
        (*infos)[pawn] = info;
        seen->push_back({pawn, info.number, info.spawned, info.rider_id});
      }
      pawn = next;
    }
  };
  return guest_call::Guarded(scan);
}

void UpdateEscorts(const std::vector<ReaverSeen>& seen) {
  State& state = EscortState();
  const EscortSet set = PlanEscorts(seen, &state.rider_of);
  state.lead = set.lead;
  state.slots.clear();
  for (const Escort& escort : set.escorts) {
    state.slots[escort.actor] = escort.slot;
  }
  for (auto it = state.on_rail.begin(); it != state.on_rail.end();) {
    if (state.slots.count(it->first) == 0) {
      it = state.on_rail.erase(it);
    } else {
      ++it;
    }
  }
}

bool MakeEscortsSafe(uint8_t* base) {
  State& state = EscortState();
  auto make_safe = [&] {
    for (const auto& [actor, slot] : state.slots) MakeSafe(base, actor, state.lead);
  };
  return guest_call::Guarded(make_safe);
}

bool NeedsMove(const ScanInfo& current, const Rot& rot, const Vec3& step) {
  if (current.pitch != rot.pitch) return true;
  if (current.yaw != rot.yaw) return true;
  if (current.roll != rot.roll) return true;
  return double(step.x) * step.x + double(step.y) * step.y + double(step.z) * step.z >= 1.0;
}

bool MoveEscort(const PPCContext& ctx, uint8_t* base, uint32_t world, const Escort& escort,
                 uint32_t block, const ScanInfo& lead, const ScanInfo& current) {
  const Vec3 rail{lead.x, lead.y, lead.z};
  const Rot rot{lead.pitch, lead.yaw, lead.roll};
  const Vec3 dest = PlaceInFormation(rail, rot, escort.slot);
  const Vec3 step{dest.x - current.x, dest.y - current.y, dest.z - current.z};
  if (!NeedsMove(current, rot, step)) return true;
  bool invoked = false;
  auto move = [&] {
    FillMoveBlock(base, block, step, rot.pitch, rot.yaw, rot.roll);
    invoked = guest_call::Invoke(ctx, base, kMoveActorFn,
                                 {world, escort.actor, block, block + 12, 0, block + 24});
  };
  return guest_call::Guarded(move) && invoked;
}

bool MoveOffRailEscorts(const PPCContext& ctx, uint8_t* base, uint32_t world,
                         const std::map<uint32_t, ScanInfo>& infos) {
  State& state = EscortState();
  if (state.lead == 0 || state.slots.empty()) return true;
  const auto lead = infos.find(state.lead);
  if (lead == infos.end()) return true;
  const uint32_t block = AlignedMoveBlock(ctx, base);
  if (block == 0) return false;
  for (const auto& [actor, slot] : state.slots) {
    if (state.on_rail[actor]) continue;
    const auto current = infos.find(actor);
    if (current == infos.end()) continue;
    if (!MoveEscort(ctx, base, world, {actor, slot}, block, lead->second, current->second)) {
      return false;
    }
  }
  return true;
}

void EscortTick(const PPCContext& ctx, uint8_t* base) {
  bool is_client = false;
  bool netmode_read = false;
  auto read_netmode = [&] {
    const uint32_t world_info = dev_commands::WorldInfoOf(base, dev_commands::kGameGlobals);
    if (world_info == 0) return;
    is_client = guest::LoadU8(base, world_info + dev_commands::layout::kWorldInfoNetMode) ==
                dev_commands::layout::kNetModeClient;
    netmode_read = true;
  };
  if (!guest_call::Guarded(read_netmode) || !netmode_read) {
    ClearState(true);
    return;
  }
  if (DecideEscortGate(is_client, coop_tanks::Enabled(), REXCVAR_GET(gow2_coop_leash),
                       script_patch::CoopStage1Applied()) == EscortGate::kOff) {
    ClearState(true);
    return;
  }
  const uint32_t name_index = ReaverNameIndex(ctx, base);
  if (name_index == 0) {
    ClearState(true);
    return;
  }
  std::vector<ReaverSeen> seen;
  std::map<uint32_t, ScanInfo> infos;
  uint32_t world = 0;
  if (!ScanReavers(base, name_index, &world, &seen, &infos)) {
    ClearState(true);
    return;
  }
  UpdateEscorts(seen);
  if (!MakeEscortsSafe(base)) {
    ClearState(true);
    return;
  }
  if (!MoveOffRailEscorts(ctx, base, world, infos)) {
    ClearState(true);
    return;
  }
  State& state = EscortState();
  for (auto& [actor, rail] : state.on_rail) rail = false;
  LogAdopted(base, infos);
  LogSet(base);
}

[[maybe_unused]] const bool kEscortRegistered =
    (rex::glue::AddEngineTickListener(&EscortTick), true);

}  // namespace

void PrepareEscort(uint8_t* base, uint32_t vehicle, uint32_t lead) {
  if (vehicle == 0) return;
  auto work = [&] { MakeSafe(base, vehicle, lead); };
  guest_call::Guarded(work);
}

}  // namespace rex::glue::coop_escort

REX_EXTERN(__imp__sub_824A8028);
REX_HOOK_RAW(sub_824A8028) {
  auto& state = rex::glue::coop_escort::EscortState();
  if (state.slots.empty()) {
    __imp__sub_824A8028(ctx, base);
    return;
  }
  const uint32_t actor = ctx.r3.u32;
  const auto it = state.slots.find(actor);
  if (it == state.slots.end() || state.lead == 0) {
    __imp__sub_824A8028(ctx, base);
    return;
  }
  ctx.r3.u32 = state.lead;
  __imp__sub_824A8028(ctx, base);
  state.on_rail[actor] = (ctx.r3.u32 != 0);
}

REX_EXTERN(__imp__sub_8291D028);
REX_HOOK_RAW(sub_8291D028) {
  auto& state = rex::glue::coop_escort::EscortState();
  if (!state.slots.empty()) {
    const uint32_t actor = ctx.r3.u32;
    const auto it = state.slots.find(actor);
    if (it != state.slots.end()) {
      const uint32_t pos = ctx.r4.u32;
      const uint32_t rot = ctx.r5.u32;
      const int slot = it->second;
      auto rewrite = [&] {
        const rex::glue::coop_escort::Vec3 rail{
            rex::glue::coop_escort::LoadFloat(base, pos),
            rex::glue::coop_escort::LoadFloat(base, pos + 4),
            rex::glue::coop_escort::LoadFloat(base, pos + 8)};
        const rex::glue::coop_escort::Rot angles{
            int32_t(rex::glue::guest::LoadU32(base, rot)),
            int32_t(rex::glue::guest::LoadU32(base, rot + 4)),
            int32_t(rex::glue::guest::LoadU32(base, rot + 8))};
        const rex::glue::coop_escort::Vec3 out =
            rex::glue::coop_escort::PlaceInFormation(rail, angles, slot);
        rex::glue::coop_escort::StoreFloat(base, pos, out.x);
        rex::glue::coop_escort::StoreFloat(base, pos + 4, out.y);
        rex::glue::coop_escort::StoreFloat(base, pos + 8, out.z);
      };
      rex::glue::guest_call::Guarded(rewrite);
    }
  }
  __imp__sub_8291D028(ctx, base);
}
