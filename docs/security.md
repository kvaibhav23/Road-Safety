# Security of SANKET

## What works now, in the prototype

- Every message carries a 4-byte security code (HMAC-SHA256, shortened). A changed or made-up message is refused. Tests: every single-byte change, and scenario S12.
- Messages older than 10 s and impossible positions are refused, so an old recording cannot be replayed later.
- The temporary ID changes every 10 minutes and at each start. No name or vehicle number is ever sent.
- The fitting page works only over the box's own Wi-Fi, for 10 minutes, with a random password for each box. There is no internet connection.
- Cutting the seal or the battery wire is written in the log.

## Known gaps in the prototype

- **All prototypes share one test key, and it is printed in this repository.** Anyone who reads it can make messages that pass the check. Use it only for tests.
- The flash memory is not encrypted. A person with the box and a USB cable can read or replace the program.
- A recorded message can still be replayed within 10 s near the same place.
- A strong radio jammer can block all messages. The driver then gets no warning, the same as without SANKET.
- The position is sent openly. Someone nearby can hear that a vehicle has stopped there.

## Before a product

These steps are **permanent** on the chip. Do them only on production boxes, never on a prototype.

1. Make keys on an offline computer. Never put them in this repository.
2. Choose how boxes trust each other. One secret key per box is good against theft, but another box cannot check a message made with a key it does not know. A 4-byte shared code is small and simple, but one opened box gives away the key. A product needs an agreed answer, for example group keys that change with time. The 30-byte message has no room for a full public-key signature, so this needs a new message version.
3. Turn on flash encryption in release mode (`espefuse.py`, `CONFIG_SECURE_FLASH_ENC_ENABLED`).
4. Turn on secure boot v2, so only signed programs run (`CONFIG_SECURE_BOOT_V2_ENABLED`). Keep the signing key offline and have a backup.
5. Turn off USB and JTAG access with the chip's eFuses.
6. Sign every update, and refuse older versions.
7. Ask an outside person to test it.
