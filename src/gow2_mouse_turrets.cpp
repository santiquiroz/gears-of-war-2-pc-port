// gow2 - ReXGlue Recompiled Project
//
// Mouse look in turrets and vehicles: full turning with the mouse.
#include "gow2_mouse_turrets.h"

#include <cstdint>
#include <cstring>
#include <optional>

#include <rex/cvar.h>

#include "gow2_dev_commands.h"
#include "gow2_dev_guest_calls.h"
#include "gow2_guest.h"
#include "gow2_mouse_turrets_plan.h"

REXCVAR_DEFINE_BOOL(gow2_mouse_turrets, true, "input",
                    "Turrets and vehicles turn with the mouse like the view on foot: no console "
                    "turn clamp, no slowed mounted guns, and pushing the mouse against the view "
                    "limit of a Reaver looks behind like the stick does (restart to change)");

namespace rex::glue::mouse_turrets {
namespace {

constexpr uint32_t kPawnVehicle = 1344;
constexpr uint32_t kClientInterfaceOff = 60;
constexpr uint32_t kVehicleConsoleTurningMask = 0x00800000;
constexpr uint32_t kWorldConsoleClampOff = 636;
constexpr uint32_t kWorldConsoleClampMask = 0x00100000;
constexpr uint32_t kReaverFlipSeconds = 2432;
constexpr uint32_t kPcTargeting = 1456;
constexpr uint32_t kTargetingMask = 0x00200000;
constexpr uint32_t kTurretRateHip = 1116;
constexpr uint32_t kTurretRateAim = 1120;

enum class Kind { kOther, kVehicle, kPassenger, kTurret };

struct Classification {
  Kind kind = Kind::kOther;
  uint32_t vehicle = 0;
  bool ride_reaver = false;
};

struct CacheEntry {
  bool valid = false;
  uint32_t pawn = 0;
  uint32_t pawn_class = 0;
  uint32_t vehicle = 0;
  Classification classification;
};

CacheEntry& ClassCache() {
  static CacheEntry entry;
  return entry;
}

uint32_t& ClearedWorld() {
  static uint32_t world = 0;
  return world;
}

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

uint32_t LocalPawn(uint8_t* base, uint32_t client, uint32_t* pc_out) {
  if (client < kClientInterfaceOff) {
    *pc_out = 0;
    return 0;
  }
  // The viewport holds the FViewportClient interface inside the UObject.
  const uint32_t object = client - kClientInterfaceOff;
  const uint32_t engine = guest::LoadU32(base, object + dev_commands::layout::kObjOuter);
  if (engine == 0) {
    *pc_out = 0;
    return 0;
  }
  static uint32_t validated = 0;
  if (engine != validated) {
    if (!dev_commands::ClassChainHas(base, dev_commands::kGameGlobals, engine, "GameEngine")) {
      *pc_out = 0;
      return 0;
    }
    validated = engine;
  }
  const uint32_t pc = dev_commands::LocalPlayerController(base, dev_commands::kGameGlobals, engine);
  *pc_out = pc;
  if (pc == 0) return 0;
  return guest::LoadU32(base, pc + dev_commands::layout::kControllerPawn);
}

uint32_t ProbeVehicle(uint8_t* base, uint32_t pawn) {
  if (pawn == 0) return 0;
  if (dev_commands::ClassChainHas(base, dev_commands::kGameGlobals, pawn, "GearVehicle")) {
    return pawn;
  }
  if (dev_commands::ClassChainHas(base, dev_commands::kGameGlobals, pawn, "GearWeaponPawn")) {
    return guest::LoadU32(base, pawn + kPawnVehicle);
  }
  return 0;
}

Classification ClassifyFresh(uint8_t* base, uint32_t pawn, uint32_t vehicle) {
  Classification out;
  out.vehicle = vehicle;
  if (pawn == 0) return out;
  if (dev_commands::ClassChainHas(base, dev_commands::kGameGlobals, pawn, "GearVehicle")) {
    out.kind = Kind::kVehicle;
  } else if (dev_commands::ClassChainHas(base, dev_commands::kGameGlobals, pawn,
                                         "GearWeaponPawn")) {
    out.kind = Kind::kPassenger;
  } else if (dev_commands::ClassChainHas(base, dev_commands::kGameGlobals, pawn, "Turret")) {
    out.kind = Kind::kTurret;
  } else {
    return out;
  }
  out.ride_reaver =
      vehicle != 0 &&
      dev_commands::ClassChainHas(base, dev_commands::kGameGlobals, vehicle,
                                  "Vehicle_RideReaver_Base");
  return out;
}

uint32_t CachedVehicle(uint8_t* base, uint32_t pawn, Kind kind) {
  if (kind == Kind::kVehicle) return pawn;
  if (kind == Kind::kPassenger) return guest::LoadU32(base, pawn + kPawnVehicle);
  return 0;
}

Classification Classify(uint8_t* base, uint32_t pawn) {
  if (pawn == 0) return Classification{};
  const uint32_t pawn_class = guest::LoadU32(base, pawn + dev_commands::layout::kObjClass);
  CacheEntry& cache = ClassCache();
  if (cache.valid && cache.pawn == pawn && cache.pawn_class == pawn_class &&
      CachedVehicle(base, pawn, cache.classification.kind) == cache.vehicle) {
    return cache.classification;
  }
  const uint32_t vehicle = ProbeVehicle(base, pawn);
  const Classification fresh = ClassifyFresh(base, pawn, vehicle);
  cache.valid = true;
  cache.pawn = pawn;
  cache.pawn_class = pawn_class;
  cache.vehicle = vehicle;
  cache.classification = fresh;
  return fresh;
}

void UpdateConsoleClamp(uint8_t* base, bool mouse_last, bool console_turning) {
  const uint32_t world = dev_commands::WorldInfoOf(base, dev_commands::kGameGlobals);
  if (world == 0) return;
  const uint32_t flags = guest::LoadU32(base, world + kWorldConsoleClampOff);
  if (!ConsoleClampWanted(mouse_last, console_turning)) {
    if ((flags & kWorldConsoleClampMask) != 0) {
      guest::StoreU32(base, world + kWorldConsoleClampOff, flags & ~kWorldConsoleClampMask);
      ClearedWorld() = world;
    }
    return;
  }
  if (ClearedWorld() != 0 && world == ClearedWorld()) {
    if ((flags & kWorldConsoleClampMask) == 0) {
      guest::StoreU32(base, world + kWorldConsoleClampOff, flags | kWorldConsoleClampMask);
    }
    ClearedWorld() = 0;
  }
}

void RestoreClearedClamp(uint8_t* base) {
  if (ClearedWorld() == 0) return;
  const uint32_t world = dev_commands::WorldInfoOf(base, dev_commands::kGameGlobals);
  if (world != ClearedWorld()) {
    ClearedWorld() = 0;
    return;
  }
  const uint32_t flags = guest::LoadU32(base, world + kWorldConsoleClampOff);
  if ((flags & kWorldConsoleClampMask) == 0) {
    guest::StoreU32(base, world + kWorldConsoleClampOff, flags | kWorldConsoleClampMask);
  }
  ClearedWorld() = 0;
}

void UpdateReaverFlip(uint8_t* base, bool mouse_last, const Classification& classification) {
  if (!classification.ride_reaver) return;
  const float current = LoadFloat(base, classification.vehicle + kReaverFlipSeconds);
  const std::optional<float> next = FlipSeconds(mouse_last, current);
  if (next.has_value()) StoreFloat(base, classification.vehicle + kReaverFlipSeconds, *next);
}

double TurretScale(uint8_t* base, uint32_t pc, uint32_t pawn, bool mouse_last) {
  const bool targeting =
      (guest::LoadU32(base, pc + kPcTargeting) & kTargetingMask) != 0;
  const float rate = LoadFloat(base, pawn + (targeting ? kTurretRateAim : kTurretRateHip));
  return CountsScale(mouse_last, rate);
}

}  // namespace

double PrepareMouseLook(uint8_t* base, uint32_t client, bool mouse_last) {
  if (!REXCVAR_GET(gow2_mouse_turrets)) {
    auto restore = [&] { RestoreClearedClamp(base); };
    guest_call::Guarded(restore);
    return 1.0;
  }
  double scale = 1.0;
  auto work = [&] {
    uint32_t pc = 0;
    const uint32_t pawn = LocalPawn(base, client, &pc);
    if (pc == 0) return;
    const Classification classification = Classify(base, pawn);
    const bool console_turning =
        classification.kind == Kind::kVehicle &&
        (guest::LoadU32(base, pawn + kPawnVehicle) & kVehicleConsoleTurningMask) != 0;
    UpdateConsoleClamp(base, mouse_last, console_turning);
    UpdateReaverFlip(base, mouse_last, classification);
    if (classification.kind == Kind::kTurret) {
      scale = TurretScale(base, pc, pawn, mouse_last);
    }
  };
  if (!guest_call::Guarded(work)) return 1.0;
  return scale;
}

}  // namespace rex::glue::mouse_turrets
