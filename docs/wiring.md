# Wiring and pin map (hardware Rev F)

Schematic: [`hardware/schematic/mas_electrical_revF.pdf`](../hardware/schematic/mas_electrical_revF.pdf) (KiCad source in the same folder).

![Schematic Rev F](../hardware/schematic/mas_electrical_revF.png)

## Arduino Mega pins

| Pin | Net | Connects to | Notes |
|---|---|---|---|
| D2 | `ESTOP_SENSE` | E-stop NC2 (other side to GND) | INPUT_PULLUP; HIGH = stop pressed or wire broken |
| D4 | `ACT_DIR` | MD13S DIR (yellow) | Actuator direction |
| D5 | `ACT_PWM` | MD13S PWM (white) | Actuator on/speed |
| D6 | `BTN_UP` | UP button (other leg to GND) | INPUT_PULLUP, pressed = LOW |
| D7 | `BTN_DOWN` | DOWN button (other leg to GND) | INPUT_PULLUP, pressed = LOW |
| D8 | `FAULT_LED` | 220 Ω → red LED → GND | Status light |
| D9 | `PUMP_PWM` | MOSFET module TRIG | Pump on/off |
| D13 | `STATUS_LED` | Onboard LED | Same states as the red LED |
| D20 / D21 | `SDA` / `SCL` | Valve driver (0x20), AS5600 (0x36) | I2C |
| A0 | `P_FLEX` | Flex transducer signal | Must be connected (a floating input reads high) |
| A1 | `ASSIST_DIAL` | 10 kΩ dial wiper | Outer pins to 5 V and GND |
| A2 | `P_EXTEND` | Extend transducer signal | Must be connected |
| A3 | `ACT_POS` | Actuator pot wiper (yellow) | 0 (in) to ~610 (out) |

## Power nets

| Net | Source | Feeds |
|---|---|---|
| `+12V_FUSED` | Battery → 7.5 A fuse | Toggle, relay COM (30) |
| `+12V_ON` | Toggle output | Buck converter, e-stop NC1 → relay coil (86), green LED (1 kΩ) |
| `+12V_SW` | Relay NO (87) | Pump MOSFET module, valve driver V+, MD13S (cut by the e-stop) |
| `+5V` | Buck output | Mega 5V, valve-driver logic, transducers, dial, encoder, actuator pot |
| `GND` (big, 18 AWG) | Battery − | Buck IN−, pump module, valve driver power, MD13S power, relay 85 |
| `GND` (small, 22 AWG) | Buck OUT− | All logic and sensor grounds, buttons, LEDs |

The small and big grounds join at **one point only**: the buck converter's OUT− terminal.

Splices inside the enclosure use lever nuts, so connections can be serviced without cutting wires.

## Status lights

| Red LED | Onboard L | State |
|---|---|---|
| Off | Solid | RUNNING |
| Slow blink | Slow blink | ARMING: turn the dial to zero |
| Fast blink | Fast blink | STOPPED: e-stop pressed |
| Solid | Double flash | FAULT: cycle power |

## Enclosure

![Electronics box layout](../hardware/enclosure/box_layout_revC.png)
