// gow2 - ReXGlue Recompiled Project
#pragma once

#include <cstdint>
#include <map>
#include <vector>

namespace rex::glue::coop_escort {

struct Vec3 {
  float x = 0, y = 0, z = 0;
};
struct Rot {
  int32_t pitch = 0, yaw = 0, roll = 0;  // 65536 is a full turn
};

struct ReaverSeen {
  uint32_t actor = 0;
  uint32_t number = 0;
  bool spawned = false;
  uint32_t rider_id = 0;
};
struct Escort {
  uint32_t actor = 0;
  int slot = 0;
};

enum class EscortGate { kOff, kHost, kClient };

EscortGate DecideEscortGate(bool is_client, bool tanks_enabled, bool leash_enabled,
                            bool stage1_applied);

struct EscortSet {
  uint32_t lead = 0;
  std::vector<Escort> escorts;
};

EscortSet PlanEscorts(const std::vector<ReaverSeen>& seen,
                      std::map<uint32_t, uint32_t>* rider_of);

Vec3 FormationOffset(int slot);
Vec3 PlaceInFormation(const Vec3& rail, const Rot& rot, int slot);
uint32_t PickLead(const std::vector<ReaverSeen>& seen);
std::vector<Escort> AssignSlots(const std::vector<ReaverSeen>& seen,
                                std::map<uint32_t, uint32_t>* rider_of);

}  // namespace rex::glue::coop_escort
