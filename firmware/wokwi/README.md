# Running the chip program in Wokwi

**We have not run this.** Wokwi needs a free licence token and there was none on the build machine. The chip program did run in another emulator, Espressif QEMU: see `evidence/chip-emulator.txt`.

What is ready: the circuit (`diagram.json`, pins as in `data/netlist.csv`), a virtual GPS that sends real NMEA text, and a virtual SX1276 radio that prints each 30-byte message as hex. The two chip files compile without warnings against Wokwi's header; how they behave inside Wokwi is untested.

1. Get a free token at wokwi.com and set it: `export WOKWI_CLI_TOKEN=...`. Never put it in this folder.
2. `make firmware`
3. In this folder: `wokwi-cli chip compile chips/sanket-gps.chip.c -o chips/sanket-gps.chip.wasm`, and the same for `sanket-radio`.
4. `wokwi-cli --timeout 100000 --serial-log-file ../../evidence/wokwi.txt .`

Expect: `message vectors 3 of 3`, then `RADIO` lines after the vehicle slows down at 60 s, and both LEDs blinking about 10 s after it stands still.
Battery voltage is not wired in this circuit. If the program reads it as a cut wire, add a 1.0 V source on GPIO0.
