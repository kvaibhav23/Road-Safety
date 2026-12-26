# Field test plan: two boxes in two vehicles

**Not done yet.** This is only the plan. Do it after the table test (SOP Part B) passes.

## Rules that come first

- Only on an **empty private road** with the owner's written permission. Never on a public road.
- One driver and one passenger in each moving vehicle. The passenger watches the laptop. The driver never does.
- A marshal at each end with a phone or walkie-talkie. Anyone can say "stop".
- The stopped vehicle stands beside the lane, not in it. The moving vehicle passes with a free lane.
- Daylight, dry road, seat belts. Nobody stands on the road.
- Check with the radio authority's rules before sending. Keep to 25 mW and 866 MHz.

## Runs

The firmware warns only above 50 km/h own speed. Start with step 1, and go faster only if the road is long enough to stop twice over.

| Step | What | Speed | Times | Expect |
|---|---|---|---|---|
| 1 | Both vehicles parked, 50, 100, 200, 400, 800 m apart | 0 | 50 messages each | Write down how many are heard |
| 2 | Box 1 stopped, vehicle 2 arrives from behind | 55 km/h | 10 | First voice about 15 s before, near 230 m |
| 3 | Same, vehicle 2 comes from the other side | 55 km/h | 10 | Silence |
| 4 | Same as step 2, with a truck or bus between | 55 km/h | 10 | Write down the distance, even if late |
| 5 | Box 1 parked 18 m and 35 m beside the road | 55 km/h | 10 each | 18 m may warn wrongly. Count it |
| 6 | Box moved to different places on the dashboard | 0 | 3 places | Time to first GPS position |

## What to save

Both serial logs, a GPX track from a phone in each vehicle, the time of each voice, weather, road surface, photos of the fitting. Put them in `evidence/field/DATE/`. Keep failed runs too. The GPX tracks can be replayed in the Studio.

## Stop the test if

A box restarts, gets hot, blinks when it should not, the vehicle shows a warning light, or anyone feels unsafe.
