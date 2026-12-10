# ShedlYnk wiring (ESP32-S3 LCD build)

Written Nov 22 2026, updated for firmware 1.3.2+ (commands to the Nano go out on IO14).

Parts: LCDwiki ES3C40P (ESP32-S3, 4.0" LCD), Arduino Nano bus bridge (classic 328P), DHT22, 0-25 V voltage
module (divides by 5), buck converter 12 V -> 5 V, a 10k / 20k voltage divider.
No external LED: the on-board RGB LED on IO42 does heartbeat and status.

## Power
- 12 V battery -> 3 A fuse -> buck converter (set to 5.0-5.1 V with nothing connected).
- Buck +5 V -> S3 UART plug 5V pin AND Nano 5V pin (not VIN).
- All grounds common: battery -, buck -, Nano GND, S3 GND, sensors.

## S3 UART plug (4-pin MX 1.25)
| S3 pin | Goes to | Note |
|---|---|---|
| 5V | Buck +5 V | |
| GND | Buck - / Nano GND | |
| TXD (IO43) | not connected | has a series resistor on the board - too weak to pull some Nanos' RX0 low (firmware 1.3.2+ uses IO14 instead) |
| RXD (IO44) | Divider tap | Nano TX1 -> divider top; never straight in |

Divider: Nano TX1 -> R1 -> tap -> S3 RXD; tap -> R2 -> GND; R2 = 2 x R1 (1k/2k or 10k/20k).
Tap should read 3.0-3.4 V with 5 V in. About 2.5 V = two equal resistors: likely works, no margin
(the S3's guaranteed HIGH is 2.48 V) - swap the ground-side one for 20k. About 1.7 V = it's in backwards.

## Commands to the Nano
| S3 pin | Goes to | Note |
|---|---|---|
| IO14 on the IO header | Nano RX0 | direct, full drive strength |

## DHT22
| DHT22 | Goes to |
|---|---|
| + | 3.3V on the I2C plug |
| DATA | IO21 on the IO header (10k pull-up to 3.3 V if it's a bare sensor) |
| - | GND on the I2C plug |

On a lead outside the stand (the board and backlight warm the stand).

## 12 V voltage module
| Module | Goes to |
|---|---|
| Screw VCC | Battery + (after the fuse, at the battery) |
| Screw GND | Battery - |
| Pin S | IO2 on the IO header (ADC1) |
| Pin - | GND on the I2C plug |
| Pin + | not connected |

12.6 V -> 2.52 V at IO2, 14.6 V -> 2.92 V. Calibrate on the VOLTS tab.

## Nano
5V <- buck, GND <- buck, TX1 -> divider top, RX0 <- S3 IO14.
Heater 1 blue -> D2, heater 2 blue -> D3, both blacks -> GND. Heater red wires: leave alone.
(SETUP > SYSTEM can swap which pin is heater 1.) Only one bridge on a blue wire at a time.

## IO header after this
IO21 DHT22, IO2 battery volts, IO14 Nano RX0, IO3 spare (button). I2C plug SCL IO15 / SDA IO16 unused
(shared with touch at 0x38).

## Rules
- Don't plug S3 USB-C into the PC while the buck is feeding it (diode between UART 5V and USB not confirmed).
- Pull the IO14 wire off the Nano's RX0 to flash the Nano (the S3 holds RX0).
- First power-up with the UART plug off the S3: check 5.0 V, ~3.3 V on the RXD lead (only once the Nano
  has the bridge on it - before that, test the divider from the 5V pin), battery/5 on the IO2 lead.
