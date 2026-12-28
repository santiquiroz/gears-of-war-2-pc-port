// gow2 - ReXGlue Recompiled Project
#include "gow2_coop_escort_plan.h"

#include <algorithm>
#include <cmath>

namespace rex::glue::coop_escort {
namespace {

constexpr double kTurn = 65536.0;
constexpr double kPi = 3.14159265358979323846;

constexpr float kSlots[][3] = {
    {-350, -750, 150}, {-900, -250, 400}, {-1250, -900, 250},
    {-1500, 300, 500}, {-1900, -500, 350}, {-2200, 400, 650},
};
constexpr int kLastSlot = 5;

int ClampSlot(int slot) { return std::clamp(slot, 0, kLastSlot); }

}  // namespace

Vec3 FormationOffset(int slot) {
  const float* row = kSlots[ClampSlot(slot)];
  return {row[0], row[1], row[2]};
}

Vec3 PlaceInFormation(const Vec3& rail, const Rot& rot, int slot) {
  const Vec3 off = FormationOffset(slot);
  const double p = double(rot.pitch) * (2.0 * kPi / kTurn);
  const double y = double(rot.yaw) * (2.0 * kPi / kTurn);
  const double cp = std::cos(p);
  const double fx = cp * std::cos(y), fy = cp * std::sin(y), fz = std::sin(p);
  const double rx = -std::sin(y), ry = std::cos(y);
  return {float(rail.x + fx * off.x + rx * off.y),
          float(rail.y + fy * off.x + ry * off.y),
          float(rail.z + fz * off.x + off.z)};
}

EscortGate DecideEscortGate(bool is_client, bool tanks_enabled, bool leash_enabled,
                            bool stage1_applied) {
  if (is_client) return EscortGate::kClient;
  if (tanks_enabled && leash_enabled && stage1_applied) return EscortGate::kHost;
  return EscortGate::kOff;
}

EscortSet PlanEscorts(const std::vector<ReaverSeen>& seen,
                      std::map<uint32_t, uint32_t>* rider_of) {
  EscortSet out;
  out.lead = PickLead(seen);
  std::vector<Escort> escorts = AssignSlots(seen, rider_of);
  if (out.lead == 0) return out;
  out.escorts = std::move(escorts);
  return out;
}

uint32_t PickLead(const std::vector<ReaverSeen>& seen) {
  uint32_t lead = 0;
  uint32_t best = 0;
  for (const ReaverSeen& reaver : seen) {
    if (reaver.spawned) continue;
    if (lead == 0 || reaver.number < best) {
      lead = reaver.actor;
      best = reaver.number;
    }
  }
  return lead;
}

std::vector<Escort> AssignSlots(const std::vector<ReaverSeen>& seen,
                                std::map<uint32_t, uint32_t>* rider_of) {
  if (rider_of != nullptr) {
    for (auto it = rider_of->begin(); it != rider_of->end();) {
      bool gone = true;
      for (const ReaverSeen& reaver : seen) {
        if (reaver.actor == it->first) {
          gone = false;
          break;
        }
      }
      if (gone) {
        it = rider_of->erase(it);
      } else {
        ++it;
      }
    }
    for (const ReaverSeen& reaver : seen) {
      if (reaver.spawned && reaver.rider_id != 0) (*rider_of)[reaver.actor] = reaver.rider_id;
    }
  }
  std::vector<ReaverSeen> known, unknown;
  for (const ReaverSeen& reaver : seen) {
    if (!reaver.spawned) continue;
    uint32_t rider = reaver.rider_id;
    if (rider == 0 && rider_of != nullptr) {
      const auto it = rider_of->find(reaver.actor);
      if (it != rider_of->end()) rider = it->second;
    }
    if (rider != 0) {
      known.push_back(reaver);
    } else {
      unknown.push_back(reaver);
    }
  }
  const auto by_rider = [rider_of](const ReaverSeen& a, const ReaverSeen& b) {
    uint32_t ra = a.rider_id, rb = b.rider_id;
    if (ra == 0 && rider_of != nullptr) {
      const auto it = rider_of->find(a.actor);
      if (it != rider_of->end()) ra = it->second;
    }
    if (rb == 0 && rider_of != nullptr) {
      const auto it = rider_of->find(b.actor);
      if (it != rider_of->end()) rb = it->second;
    }
    return ra < rb;
  };
  std::sort(known.begin(), known.end(), by_rider);
  std::sort(unknown.begin(), unknown.end(),
            [](const ReaverSeen& a, const ReaverSeen& b) { return a.number < b.number; });
  std::vector<Escort> out;
  for (const ReaverSeen& reaver : known) out.push_back({reaver.actor, int(out.size())});
  for (const ReaverSeen& reaver : unknown) out.push_back({reaver.actor, int(out.size())});
  return out;
}

}  // namespace rex::glue::coop_escort
