# Wiring

Board: ESP32 DevKit (ESP32-D0WD-V3, CP2102 USB, 38 pins). Pin numbers are the `G` labels on the
board; `SP` is GPIO36 and `SN` is GPIO39. The firmware's pin map is `firmware/include/pins.h`:
change it there if the breadboard is wired differently.

| What              | ESP32 pin   | Notes                                                                        |
| ----------------- | ----------- | ---------------------------------------------------------------------------- |
| Pan servo signal  | G18         | Servo power from a separate 5 V supply, not the board's V5 pin               |
| Tilt servo signal | G19         | Same supply; connect its GND to the ESP32 GND                                |
| LDR top-left      | G32         |                                                                              |
| LDR top-right     | G33         |                                                                              |
| LDR bottom-left   | SP (GPIO36) | Input-only pin                                                               |
| LDR bottom-right  | SN (GPIO39) | Input-only pin                                                               |
| Panel voltage     | G34         | Through a divider: the firmware assumes 1:11 (e.g. 100 kΩ / 10 kΩ), max 36 V |
| Panel current     | G35         | Current-sense amplifier output, firmware assumes 2.5 V per A                 |
| MPU6050 SDA       | G21         | MPU6050 VCC to 3V3, GND to GND, AD0 to GND (address 0x68)                    |
| MPU6050 SCL       | G22         |                                                                              |

## LDRs

Each LDR is half of a voltage divider: **LDR from 3V3 to the pin, 10 kΩ from the pin to GND.**
More light then gives a higher reading. Mount the four in a 2×2 cross on the panel with a small
divider (a cardboard or plastic "+" about 3–5 cm tall) between them, so a side is shaded when the
panel is not facing the sun.

The admin dashboard shows the four raw readings (0–4095) and a dot that moves toward the light.
Cover one LDR with a finger: its number should drop and the dot should move away from it.

## Calibration (`firmware/include/pins.h`, `kTracker`)

- Panel turns **away** from the light: set `invertPan` or `invertTilt` to `true`.
- LDR and resistor swapped in the divider (readings drop in light): set `brightIsHigh = false`.
- Panel never moves in auto: the light may be under `darkTotal` (sum of the four readings).
- Hunting back and forth around the sun: raise `deadband` (default 0.06 = 6%).

Voltage and current scaling is in `sensorTask` in `firmware/src/main.cpp` (`* 11.f`, `/ 2.5f`).

## MPU6050

Optional. When it is found the dashboard shows the panel's pitch and roll (gyro + accelerometer,
complementary filter) and the temperature at the board ("Air temp", the MPU6050's own sensor: it
reads a few degrees above the air). Without it those cards say "No MPU6050" / "No sensor". The
firmware retries every 5 s, so it can be plugged in later.

## Checking the board over USB

After a reset the board prints, at 115200 baud:

```
Wi-Fi access point "SolarTracker-FA38" at 192.168.4.1
Solar tracker up. Mode auto, MPU6050 found
tel-admin: 8ba174...      (one sample telemetry frame, 5 s after boot)
```

`packages/protocol/test/firmware-bytes.test.ts` decodes a captured `tel-admin` line, so firmware
and dashboard cannot drift apart unnoticed.
