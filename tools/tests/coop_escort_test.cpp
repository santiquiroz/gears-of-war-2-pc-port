// gow2 - ReXGlue Recompiled Project
#include "gow2_coop_escort_plan.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <vector>

namespace {

using rex::glue::coop_escort::AssignSlots;
using rex::glue::coop_escort::DecideEscortGate;
using rex::glue::coop_escort::Escort;
using rex::glue::coop_escort::EscortGate;
using rex::glue::coop_escort::EscortSet;
using rex::glue::coop_escort::FormationOffset;
using rex::glue::coop_escort::PickLead;
using rex::glue::coop_escort::PlaceInFormation;
using rex::glue::coop_escort::PlanEscorts;
using rex::glue::coop_escort::ReaverSeen;
using rex::glue::coop_escort::Rot;
using rex::glue::coop_escort::Vec3;

int g_checks = 0;
int g_failures = 0;

void Check(bool ok, const char* what) {
  ++g_checks;
  if (ok) return;
  ++g_failures;
  std::printf("FAIL: %s\n", what);
}

bool Near(const Vec3& got, float x, float y, float z) {
  return std::fabs(got.x - x) <= 0.5f && std::fabs(got.y - y) <= 0.5f &&
         std::fabs(got.z - z) <= 0.5f;
}

ReaverSeen Seen(uint32_t actor, uint32_t number, bool spawned, uint32_t rider = 0) {
  ReaverSeen out;
  out.actor = actor;
  out.number = number;
  out.spawned = spawned;
  out.rider_id = rider;
  return out;
}

int SlotOf(const std::vector<Escort>& escorts, uint32_t actor) {
  for (const Escort& escort : escorts) {
    if (escort.actor == actor) return escort.slot;
  }
  return -1;
}

void TestPlaceInFormation() {
  const Vec3 rail{1000, 2000, 3000};
  Check(Near(PlaceInFormation(rail, Rot{}, 0), 650, 1250, 3150), "rot 0 parks behind the lead");
  Check(Near(PlaceInFormation(rail, {0, 16384, 0}, 0), 1750, 1650, 3150),
        "yaw 16384 parks to the side of the lead");
  Check(Near(PlaceInFormation(rail, {16384, 0, 0}, 0), 1000, 1250, 2800),
        "pitch 16384 parks below the lead");
  const Vec3 rolled = PlaceInFormation(rail, {0, 0, 8192}, 0);
  Check(Near(rolled, 650, 1250, 3150), "roll does not move the escort");
}

void TestSlotClamp() {
  Check(Near(PlaceInFormation({0, 0, 0}, Rot{}, -3), -350, -750, 150),
        "slot -3 parks like slot 0");
  Check(Near(PlaceInFormation({0, 0, 0}, Rot{}, 99), -2200, 400, 650),
        "slot 99 parks like slot 5");
  const Vec3 low = FormationOffset(-3);
  const Vec3 zero = FormationOffset(0);
  Check(low.x == zero.x && low.y == zero.y && low.z == zero.z, "offset -3 is offset 0");
  const Vec3 high = FormationOffset(99);
  const Vec3 five = FormationOffset(5);
  Check(high.x == five.x && high.y == five.y && high.z == five.z, "offset 99 is offset 5");
}

void TestEveryFormationOffset() {
  const Vec3 expected[] = {{-350, -750, 150}, {-900, -250, 400}, {-1250, -900, 250},
                           {-1500, 300, 500}, {-1900, -500, 350}, {-2200, 400, 650}};
  for (int slot = 0; slot < 6; ++slot) {
    Check(Near(FormationOffset(slot), expected[slot].x, expected[slot].y, expected[slot].z),
          "each slot uses its measured formation offset");
  }
}

void TestUnknownSlots() {
  const std::vector<ReaverSeen> seen{Seen(10, 1, false, 1), Seen(30, 7, true),
                                      Seen(40, 5, true), Seen(50, 9, true, 9)};
  const auto escorts = AssignSlots(seen, nullptr);
  Check(escorts.size() == 3, "placed Reavers never receive an escort slot");
  Check(SlotOf(escorts, 50) == 0, "known riders precede unknown riders");
  Check(SlotOf(escorts, 40) == 1 && SlotOf(escorts, 30) == 2,
        "unknown riders are ordered by Reaver number");
}

void TestPickLead() {
  Check(PickLead({Seen(1, 11, false), Seen(2, 10, false), Seen(3, 3, true)}) == 2,
        "the placed reaver with the lowest number leads");
  Check(PickLead({Seen(3, 3, true)}) == 0, "spawned reavers never lead");
  Check(PickLead({}) == 0, "no reavers means no lead");
}

void TestAssignSlots() {
  std::map<uint32_t, uint32_t> remembered;
  std::vector<ReaverSeen> seen{Seen(30, 7, true, 9), Seen(40, 5, true, 4)};
  std::vector<Escort> escorts = AssignSlots(seen, &remembered);
  Check(SlotOf(escorts, 40) == 0, "the lower rider id flies first");
  Check(SlotOf(escorts, 30) == 1, "the higher rider id flies second");
  seen[0].rider_id = 0;
  escorts = AssignSlots(seen, &remembered);
  Check(SlotOf(escorts, 40) == 0 && SlotOf(escorts, 30) == 1,
        "an empty seat keeps the remembered slot");
  seen.erase(seen.begin());
  escorts = AssignSlots(seen, &remembered);
  Check(remembered.find(30) == remembered.end(), "a gone escort leaves the memory");
  Check(SlotOf(escorts, 40) == 0, "the leftover escort keeps slot 0");
  std::vector<ReaverSeen> mixed{Seen(50, 9, true), Seen(40, 5, true, 4)};
  escorts = AssignSlots(mixed, &remembered);
  Check(SlotOf(escorts, 40) == 0 && SlotOf(escorts, 50) == 1,
        "an unknown escort flies behind the known ones");
  std::vector<ReaverSeen> plain{Seen(30, 7, true, 9), Seen(40, 5, true, 4)};
  escorts = AssignSlots(plain, nullptr);
  Check(SlotOf(escorts, 40) == 0 && SlotOf(escorts, 30) == 1,
        "a null memory still orders the escorts");
}

void TestEscortGateHostNeedsAllThree() {
  Check(DecideEscortGate(false, true, true, true) == EscortGate::kHost,
        "host with tanks, leash and stage1 runs");
  Check(DecideEscortGate(false, false, true, true) == EscortGate::kOff,
        "host without tanks stays off");
  Check(DecideEscortGate(false, true, false, true) == EscortGate::kOff,
        "host without leash stays off");
  Check(DecideEscortGate(false, true, true, false) == EscortGate::kOff,
        "host without stage1 stays off");
  Check(DecideEscortGate(false, false, false, false) == EscortGate::kOff,
        "factory one/two-player games stay off");
}

void TestEscortGateClientFollowsHost() {
  Check(DecideEscortGate(true, false, false, false) == EscortGate::kClient,
        "client follows with factory settings");
  Check(DecideEscortGate(true, true, true, true) == EscortGate::kClient,
        "client follows with full settings");
}

void TestPlanEscortsWithoutLeadKeepsNoSlots() {
  std::map<uint32_t, uint32_t> remembered;
  const std::vector<ReaverSeen> seen{Seen(30, 7, true, 9), Seen(40, 5, true, 4)};
  const EscortSet set = PlanEscorts(seen, &remembered);
  Check(set.lead == 0, "spawned reavers alone give no lead");
  Check(set.escorts.empty(), "no placed lead keeps no escort slots");
}

void TestPlanEscortsWithLeadAssignsSlots() {
  std::map<uint32_t, uint32_t> remembered;
  const std::vector<ReaverSeen> seen{Seen(10, 1, false), Seen(30, 7, true, 9),
                                     Seen(40, 5, true, 4)};
  const EscortSet set = PlanEscorts(seen, &remembered);
  Check(set.lead == 10, "the placed reaver leads");
  Check(set.escorts.size() == 2, "the spawned reavers get slots");
  Check(SlotOf(set.escorts, 40) == 0 && SlotOf(set.escorts, 30) == 1,
        "the lower rider id flies first");
}

}  // namespace

int main() {
  TestPlaceInFormation();
  TestSlotClamp();
  TestEveryFormationOffset();
  TestUnknownSlots();
  TestPickLead();
  TestAssignSlots();
  TestEscortGateHostNeedsAllThree();
  TestEscortGateClientFollowsHost();
  TestPlanEscortsWithoutLeadKeepsNoSlots();
  TestPlanEscortsWithLeadAssignsSlots();
  std::printf("%d checks, %d failures\n", g_checks, g_failures);
  return g_failures == 0 ? 0 : 1;
}
