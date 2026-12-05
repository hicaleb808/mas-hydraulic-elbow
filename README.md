# Hydraulic McKibben Elbow: Mobile Arm Support Prototype

A water-powered artificial-muscle system that helps a person with upper-limb weakness bend and straighten the elbow, with a motorized shoulder lift. Built as a proof of concept for a wheelchair-mounted **mobile arm support (MAS)**.

**ASU RAS 555 Mechatronics Device Innovation, Fall 2026. Industry partner: Barrow Neurological Institute.**

**Project page:** https://hicaleb808.github.io/mas-hydraulic-elbow/

<p align="center">
  <img src="media/photos/system_on_wheelchair_rear.jpg" width="49%" alt="Control box, pump, reservoir and pressure sensors mounted on the back of a wheelchair">
  <img src="media/photos/control_box_closed.jpg" width="49%" alt="Finished 3D-printed control box with power and status LEDs, two arcade buttons, the assist dial and the main switch">
</p>

> **Status (Dec 2026):** Proof of concept. The hydraulic, electrical and firmware subsystems are built and tested on the bench and on the chair. The muscles were not mounted to the team's mechanical arm before the end of the semester. See [What's next](#whats-next).

---

## My role

I was **team lead** of a six-person team. On the hardware, I **designed, built, wired and programmed this whole subsystem**:

- **Hydraulics:** McKibben muscles, pump, valves, check valves, relief valve, plumbing
- **Electronics:** power distribution, safety chain, control box, KiCad schematic
- **Firmware:** C++ on an Arduino Mega in PlatformIO; safety state machine, closed-loop pressure control, data logging
- **Testing:** bench test procedure, data capture and analysis

## Results at a glance

| Metric | Flex muscle | Extend muscle |
|---|---|---|
| Fill time, 0 → ~58 psi | 0.7–0.8 s | 0.7–0.8 s |
| Peak pressure over 3 cycles | 57–61 psi | 58–64 psi |
| Exhaust time, to < 1 psi | 0.5–0.6 s | 0.8–0.9 s |
| Pressure hold (no refill) | −0.02 psi/s | −0.34 psi/s (auto-refilled by firmware) |
| Muscle contraction at 60 psi | ~32 mm on a 254 mm working length (~12.5%) | same build |

The shoulder actuator (3 in stroke) runs end to end in about 7 s with live position feedback.

![Full test run: both muscles fill, hold and exhaust on command](media/graphs/full_test_run.png)

The full method, more graphs and the raw data are in [docs/test-results.md](docs/test-results.md). You can reproduce the numbers with [data/plot_test_run.py](data/plot_test_run.py).

## See it run

Both muscles filling and contracting on the bench. Click a picture to watch it on the [project page](https://hicaleb808.github.io/mas-hydraulic-elbow/#video).

<p align="center">
  <a href="https://hicaleb808.github.io/mas-hydraulic-elbow/#video"><img src="media/video/bench_both_muscles.jpg" width="49%" alt="Video still: both muscles on the bench test, with the pump at the right"></a>
  <a href="https://hicaleb808.github.io/mas-hydraulic-elbow/#video"><img src="media/video/muscles_ruler_closeup.jpg" width="49%" alt="Video still: both muscles next to a ruler"></a>
</p>

Video files: [bench test](media/video/bench_both_muscles.mp4), [close-up with ruler](media/video/muscles_ruler_closeup.mp4)

## How it works

```mermaid
flowchart LR
    subgraph Power
        BAT[12 V Li-ion<br/>5.8 Ah] --> FUSE[7.5 A fuse] --> TOG[Main toggle]
        TOG --> BUCK[Buck converter<br/>12 V to 5 V]
        TOG --> ESTOP[E-stop NC1] --> RELAY[40 A relay]
    end
    subgraph Control
        BUCK --> MEGA[Arduino Mega 2560]
        DIAL[Assist dial] --> MEGA
        BTN[UP / DOWN buttons] --> MEGA
        PT[2 x pressure<br/>transducers] --> MEGA
    end
    subgraph Actuation
        RELAY -->|12 V switched| PUMPDRV[MOSFET module] --> PUMP[12 V diaphragm pump]
        RELAY --> VDRV[I2C valve driver] --> VALVES[4 x solenoid valves]
        RELAY --> MD13S[MD13S motor driver] --> ACT[PA-01 linear actuator<br/>shoulder]
        MEGA -->|D9| PUMPDRV
        MEGA -->|I2C| VDRV
        MEGA -->|PWM + DIR| MD13S
        ACT -->|position pot| MEGA
    end
    PUMP --> VALVES --> MUSCLES[Flex + extend<br/>McKibben muscles]
```

- **Muscles.** Each muscle is a latex bladder inside a braided PET sleeve. Water pressure makes it swell, and the braid turns the swelling into a pull. Two muscles work against each other: one bends the elbow, the other straightens it.
- **Hydraulic circuit.** One pump feeds both muscles. Each muscle has its own branch with an inlet valve, a check valve, a pressure transducer and an exhaust valve. A relief valve and a return line run back to a vented reservoir.
- **Control.** The therapist's dial sets the flex target pressure. The Mega pulses the inlet and exhaust valves to hold the muscle near that target. The firmware logs a CSV line every 100 ms for analysis.
- **Shoulder.** A PA-01 linear actuator, driven by a Cytron MD13S, lifts the shoulder while the user holds a button. Its built-in pot reports the position.

Details: [schematic (PDF)](hardware/schematic/mas_electrical_revF.pdf) · [wiring and pin map](docs/wiring.md) · [enclosure layout](hardware/enclosure/box_layout_revC.png)

## Safety design

The system puts pressurized water next to a patient, so safety was designed in layers:

| Layer | What it does |
|---|---|
| **Hardware e-stop** | NC1 cuts the relay coil, which removes 12 V from the pump, valves and actuator. NC2 tells the Mega a stop happened. The Mega stays powered so it can log the event. |
| **Single fuse sized to the wiring** | A 7.5 A fuse protects every 18 AWG conductor. A firmware interlock keeps the pump (~8 A) and the actuator (≤4 A) from running at the same time, so their currents never add up. |
| **Software pump cutoff** | The pump stops at 60 psi. In test mode it restarts below 50 psi. |
| **Mechanical relief valve** | Backup if the software cutoff fails. Set at about 62 psi, below the 80 psi fault limit. |
| **Fault state machine** | A pressure sensor out of range, over-pressure, or a missing valve driver latches a FAULT, which shuts all outputs off until power is cycled. Debounced so the pump's switching spikes don't trip it falsely. |
| **Arming** | Nothing moves at power-up until the assist dial has been at zero for 0.5 s. |
| **Status LEDs** | Green = power. Red = state (off running, slow blink arming, fast blink e-stop, solid fault). Readable with the enclosure closed. |

```mermaid
stateDiagram-v2
    [*] --> ARMING: power on, auto-zero sensors
    ARMING --> RUNNING: dial at zero for 0.5 s
    RUNNING --> STOPPED: e-stop pressed
    STOPPED --> ARMING: e-stop released
    ARMING --> FAULT: sensor / over-pressure / I2C
    RUNNING --> FAULT: sensor / over-pressure / I2C
    FAULT --> [*]: cycle power to reset
```

## Engineering problems I solved

These are written up in full in [docs/engineering-log.md](docs/engineering-log.md):

1. **The pump's built-in pressure switch couldn't be tuned down to the working range.** I moved the pressure cutoff into firmware, with hysteresis, and kept the relief valve as a backup.
2. **The relief valve wasn't relieving.** About 30 psi was being lost in a long, narrow relief line at full flow. Shortening the line fixed it.
3. **Electrical noise caused false faults.** Switching the 8 A pump put spikes on the sensor readings. I added consecutive-sample debouncing to the fault checks.
4. **Water seeped into the muscles while the pump dead-headed** against closed pilot-operated valves. Fixed with a firmware rule: the pump runs only while an inlet valve is open.
5. **Sensor zero offset.** The transducers read up to 0.15 V off from nominal at 0 psi. I added auto-zeroing at startup, with a plausibility window.
6. **The muscles stopped at about 12.5% contraction.** I traced the limit to the braided sleeve's maximum diameter (~19 mm), not to pressure or length, which points to the fix for the next version.
7. **Floating analog inputs** made unconnected sensors read as 110 psi and trip faults. I documented this so the inputs are always terminated.

## Build photos

| | |
|---|---|
| ![Prototype on the wheelchair, side view](media/photos/system_on_wheelchair_side.jpg) | ![Inside the control box](media/photos/control_box_open.jpg) |
| On the wheelchair: e-stop on the left armrest, control box behind the seat | Inside the control box: Mega, 5 V converter, relay, valve driver, motor driver, battery |
| ![Both muscles on the bench](media/photos/both_muscles_bench.jpg) | ![Hydraulic bench test](media/photos/hydraulic_bench_test.jpg) |
| Both muscles plumbed for bench testing, with the shoulder actuator behind | Early hydraulic bench test: pump, tees, check valves and transducers |
| ![Valve driver bring-up](media/photos/valve_driver_bringup.jpg) | ![First bring-up](media/photos/first_bringup_mat.jpg) |
| Bringing up the four solenoid valves on the I2C driver | First bring-up: Mega, pressure transducer and e-stop on the bench |

## Bill of materials (main parts)

| Part | Function |
|---|---|
| ELEGOO Arduino Mega 2560 | Controller |
| Adafruit 6318 (MCP23017) I2C 8-channel solenoid driver | Valve driver, built-in flyback diodes |
| 4 × 12 V normally closed solenoid valves | Inlet and exhaust for each muscle |
| 12 V diaphragm pump (100 psi, 5.6 L/min) + MOSFET module | Pressure source |
| 2 × 0–100 psi transducers (0.5–4.5 V) | Muscle pressure feedback |
| Progressive Automations PA-01 actuator (3 in, 169 lb, with pot) | Shoulder lift |
| Cytron MD13S | Actuator motor driver |
| 12 V 5.8 Ah Li-ion pack, 7.5 A fuse, 40 A relay, LM2596 buck | Power and safety chain |
| Latex tubing + Alex Tech 1/2" PET expandable sleeve | McKibben muscles |

## Repository layout

```
firmware/            PlatformIO project (Arduino Mega 2560)
  platformio.ini     5 environments: 3 bench tests + phase1_test + phase1_run
  src/phase1/        main controller: state machine, pressure control, actuator, logging
  src/*_test/        one-subsystem bench tests (pressure, encoder, valves)
hardware/
  schematic/         KiCad schematic Rev F (.kicad_sch, PDF, PNG)
  enclosure/         electronics box layout
data/                full test run (CSV) + analysis/plot script
docs/                test results, engineering log, wiring and pin map
media/               photos and graphs
```

## What's next

The mechanical integration is the open item: mounting the muscles to the arm frame through a lever hinge, so their 32 mm stroke becomes elbow rotation. Beyond that:

- **More stroke:** a 3/4" sleeve over the same bladder, expected to roughly double the contraction.
- **Fix the extend-branch leak** and give each muscle its own return line, to remove the 3–10 psi cross-talk.
- **Smoother control:** proportional valves and a variable-speed pump instead of on/off switching.
- **Autonomy:** detect what the user is trying to do with EMG or force sensing, use arm angle from the AS5600 encoder and an IMU for gravity compensation, and move to a faster controller (Teensy 4.1 or ESP32-S3).
- **Quieter pump:** a foam-lined, vibration-isolated, ventilated enclosure.

## Skills demonstrated

Embedded C++ (Arduino, PlatformIO) · closed-loop control · state machines · I2C · PWM motor control · analog sensing and calibration · KiCad schematic capture · 12 V power distribution and fusing · hydraulic circuit design · soft actuators (McKibben muscles) · test design and data analysis (Python, pandas, matplotlib) · hardware debugging with a multimeter · 3D-printed enclosure design · technical documentation

## Acknowledgments

ASU Polytechnic, RAS 555 Mechatronics Device Innovation (Fall 2026), in collaboration with Barrow Neurological Institute. Team Devil's Reach.

Firmware and analysis code are released under the [MIT License](LICENSE).
