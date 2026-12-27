// Builds the road tests of data/scenarios.json and checks their "expect" lines. Used by the laptop runner and the web app.
#pragma once
#include "world.h"
namespace sim {
struct CheckRow { std::string check, expected, measured; bool pass, recordOnly; };
struct Result { std::string id, name; uint64_t seed; bool pass; std::vector<CheckRow> rows; };

int scenarioIndex(const std::string& id);
std::unique_ptr<World> build(const Options& o);            // world at the start of its warm-up, before t = 0
double scenarioSeconds(const std::string& id);             // how long the test runs after t = 0
Result runScenario(const std::string& id, uint64_t seed);

struct Approach { bool warned, inTime; double firstM; int voices; };
// One vehicle driving at constant speed towards a stopped truck. lane "1" behind it, "-1" oncoming; truckLane "beside18" = parked beside the road
Approach approach(double kmh, bool trucksBetween, uint64_t seed, const char* truckLane = "1", const char* carLane = "1", double stoodS = 0);
}  // namespace sim
