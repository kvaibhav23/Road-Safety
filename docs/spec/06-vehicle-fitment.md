# 6. Fitting SANKET in every vehicle

Machine-readable version: `data/vehicles.yaml`. The Studio's Vehicle fit tab and the SOP cards are generated from it.

## The idea that keeps it simple

Every fitting is the same four connections, whatever the vehicle:

1. **Red**: battery plus, through a fuse
2. **Black**: vehicle body
3. **Yellow** and **green**: left and right indicator wires
4. **Sound**: speaker lead (closed vehicles) or the buzzer already in the pod (open vehicles)

Hazard flashers sold in India for bikes and scooters already use this same four-wire idea and sit under the seat. So the job is known to local mechanics.

## Choose the kit

```
Does it have a cabin and speakers?
  Yes -> SANKET-4
        12 V -> K1 (car, van, pickup)
        24 V -> K2 (truck, bus)
        Hazard button springs back when pressed? -> use the BLUE wire mode
  No  -> SANKET-2
        Tractor                         -> K3
        Motorcycle                      -> K4
        Petrol scooter or moped         -> K5
        Electric, auto or e-rickshaw    -> K6 (12 V converter output only)
        No battery, or 6 V              -> not supported
```

## Where the box goes

| Rule | Why |
|---|---|
| Label side faces the sky | The GPS antenna is under the lid |
| Only plastic, glass, cloth or foam above it | Metal blocks GPS. Never under a metal tank, bonnet or steel dash |
| At least 20 cm from the engine and exhaust | Heat |
| Bolted to metal, not to a plastic panel | Harder to remove, no rattling |
| Not on an airbag, steering or brake part | Safety |
| Two-wheelers: above the wheel splash line | Water |

## Hard to remove

- Two M5 bolts whose heads snap off when tight. Removal needs a drill.
- Seal loop runs through one bolt hole. Cutting it is recorded.
- Wires join inside a glued sleeve. No plug on the outside.
- The box is locked to one vehicle number.

On two-wheelers the space is small and open, so a thief needs less time than on a car. Say this honestly. The seat lock and the bolts together are the protection.

## Limits by vehicle

| Vehicle | Limit |
|---|---|
| Newer cars | Each model needs one check, for the hazard wire and the stereo plug. Keep a list of tested models |
| Car with no reachable speaker | Use POD-B, the pod with the buzzer |
| Motorcycle | The rider's body covers part of the sky. GPS must be tested with a rider on the seat |
| Electric scooter | May lose 12 V when the key is off. Then it warns only while the key is on |
| Tractor | Metal dash and loud engine. Plastic cover and a brighter light |
| Any vehicle under warranty | Ask the dealer first. Added wiring can affect the warranty |

## First models to test

Pick one of each: a car with a normal hazard switch, a car with a push-and-release hazard button, a 24 V truck, a tractor, a 100 to 125 cc motorcycle, a petrol scooter, an electric scooter, an auto-rickshaw. Eight fittings cover all six kits.
