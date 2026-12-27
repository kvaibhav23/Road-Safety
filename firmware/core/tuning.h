// Small internal choices that data/constants.yaml does not give. Each one is listed in docs/deviations.md.
#pragma once
#include <cstdint>
namespace sanket {
namespace tune {
constexpr int kTrailStepM = 10;             // spec/04: one point every 10 m
constexpr int kTrailLengthM = 1000;         // spec/04: last 1 km
constexpr double kTrailMinM = 100;          // shorter than this = "no trail yet", all zeros
constexpr double kTrailJumpM = 250;         // a GPS jump this big starts a new trail
constexpr double kNearM = 3000;             // spec/04 rule 2
constexpr double kJumpM = 100;              // spec/04 rule 2
constexpr int kPeers = 16;                  // other vehicles remembered at once
constexpr uint32_t kPeerKeepMs = 30000;     // forget a vehicle not heard for this long
constexpr uint32_t kFixFreshMs = 3000;      // a new alert needs a GPS fix newer than this
constexpr uint32_t kFixJitterMs = 200;       // GPS readings come 1 s apart, give or take: 1.99 s counts as 2 s
constexpr uint32_t kBlindMs = 10000;        // GPS lost during an alert: carry on from the last speed for this long
constexpr uint32_t kBurstGapMs = 700;       // spec/04: three messages 0.7 s apart
constexpr int kBurstCount = 3;
// Radio law: 2.5 % (data/constants.yaml) is a class for tracking devices. The general class in India's 2021 rules is reported as 1 %,
// so the box keeps to the stricter one until the authority confirms. First kFastSends messages of any hour go every 3 s, the rest are spread out.
constexpr double kDutyLimit = 0.01;
constexpr int kFastSends = 100;             // about 5 minutes
constexpr uint32_t kBrakeTellMs = 4000;     // after hard braking on a highway: tell the vehicles behind at once, for this long
constexpr uint32_t kBusyMinMs = 20, kBusyMaxMs = 120;     // spec/04
constexpr uint32_t kIdLifeMs = 600000;      // spec/04: new ID every 10 minutes
constexpr uint32_t kSleepAfterMs = 300000, kSleepCheckMs = 60000, kSleepLookMs = 5000;   // spec/04
constexpr float kPowerCutV = 6.0f;          // below this the battery wire is gone (engine cranking dips to about 7-8 V)
constexpr float kPowerBackV = 8.0f;
constexpr uint32_t kSettleMs = 5000;        // battery voltage must stay low this long before the lamps are cut
constexpr float kRecoverV = 0.5f;           // a new stop may blink again only this far above the cut-off
constexpr uint32_t kDebounceMs = 200;       // seal and power
constexpr uint32_t kLampFaultMs = 2000;
constexpr uint32_t kHazConfirmMs = 2000;    // time to see the car's own flasher start or stop
constexpr int kHazTries = 3;
constexpr uint32_t kBehindRepeatMs = 10000;
constexpr uint32_t kLongCutS = 86400;       // spec/04: health light red after a cut over 24 h
constexpr uint32_t kWeekS = 604800;
constexpr int kCutsPerWeek = 3;             // ... or more than 3 in a week
constexpr uint8_t kVolumeFirst = 70, kVolumeLoud = 100, kVolumeInfo = 50;
}  // namespace tune
}  // namespace sanket
