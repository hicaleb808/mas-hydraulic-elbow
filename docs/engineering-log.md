# Engineering log: problems found and how I fixed them

Each entry covers what I saw, what was actually going on, and the change I made.

## 1. The pump's pressure switch couldn't be used as the cutoff

**Symptom.** The 12 V diaphragm pump has a built-in pressure switch, factory set to about 100 psi, which is far above the muscles' working range. Adjusting its screw in either direction gave no usable cutoff in the 50–70 psi range.

**Fix.** I moved the cutoff into firmware: the pump turns off above 60 psi and, in test mode, back on below 50 psi. The 10 psi band keeps it from rapid on/off cycling. The pump's own switch is left as the last-resort limit.

**Lesson.** A tuning screw on an off-the-shelf part isn't a control system. I put the limit somewhere I could measure, log and change.

## 2. The relief valve didn't relieve

**Symptom.** With the relief valve set below the cutoff, pressure kept climbing past its setting.

**Root cause.** The relief path was a long run of 1/4" tubing. At full pump flow, the tube itself dropped about 30 psi, so the valve never saw its set pressure in time. Even after the fix, the valve's opening point creeps upward under full flow.

**Fix.** I shortened the relief line. Then I made the relief valve a backup only (set at about 62 psi), with the software cutoff as the main limit and an 80 psi fault above both.

## 3. False sensor faults when the pump switched on

**Symptom.** A random "sensor out of range" fault, right as the pump started. I first read it as the pump cutting off on its own, which was wrong.

**Root cause.** Switching an ~8 A motor load put short spikes on the 5 V analog readings.

**Fix.** The fault checks now need consecutive bad samples: a sensor fault needs 5 in a row (~100 ms) and an over-pressure fault needs 3. When a sensor fault does trip, the firmware prints the raw ADC counts so the cause can be told apart.

## 4. Water seeping into the muscles with every valve closed

**Symptom.** With the inlets closed and the pump running, the muscles slowly gained pressure.

**Root cause.** The solenoid valves are pilot-operated. They need a pressure difference in the right direction to seal, and a dead-headed pump pushes past them.

**Fix.** A firmware rule: in test mode, the pump may run only while at least one inlet valve is open.

## 5. Pressure readings offset from zero

**Symptom.** Muscles that should read 0 psi showed a few psi. The transducer output at atmospheric pressure measured 0.35 V instead of the nominal 0.5 V.

**Fix.** Auto-zero at startup. Average 32 readings per sensor and use that as the zero, but only if it falls between 0.3 and 0.7 V, which is plausible for a vented sensor. Otherwise use the nominal value. The startup line in the log reports both zeros.

## 6. The muscles wouldn't contract more than ~12.5%

**Symptom.** Every muscle stopped at about 32 mm of contraction on a 254 mm working length, whatever the pressure. Air in the system made it worse (about 16 mm before bleeding, 19 mm after).

**Root cause.** Every muscle stopped at a 19.4–19.7 mm outer diameter. That is the maximum expansion of the 1/2" PET sleeve (about 50%). A McKibben muscle's contraction is set by how far the braid can open up. Once the sleeve reaches its limit, more pressure and a different length don't change the percentage.

**Fix (next version).** Use a 3/4" sleeve over the same ~13 mm bladder, expected to roughly double the contraction. For the demo, a short lever arm on the hinge turns the existing stroke into a visible elbow swing.

## 7. Cross-talk between the two muscles

**Symptom.** Exhausting one muscle raised the other by 3–10 psi.

**Root cause.** Both exhaust valves drain into one shared return line, and pilot-operated valves leak backward under that back-pressure.

**Fix.** Short term: a "relax" step that opens both exhausts together. Next version: a separate return line for each muscle.

## 8. Floating analog inputs during bring-up

**Symptom.** On the bench, with the transducers unplugged, the system sometimes reached RUNNING and sometimes faulted with "over pressure" at ~110 psi.

**Root cause.** An unconnected ADC input floats. Its reading depends on the previous channel and on nearby wiring, and a loose jumper wire acts as an antenna.

**Fix.** A documented rule: A0 and A2 always go to a real transducer. For bench tests without sensors, a 10 kΩ / 1 kΩ divider holds both inputs at ~0.45 V, which reads as 0 psi.

## 9. Actuator wouldn't move (bring-up)

**Symptom.** The MD13S power LED was on and its MA/MB lights followed the buttons, but the actuator didn't move.

**Diagnosis.** With a meter I identified the motor pair (brown/blue). A one-way 184 Ω reading turned out to be the end-of-travel diode, not a fault. Driving the motor straight from the battery confirmed it worked.

**Root cause.** A loose connection and a stale firmware upload. After reseating and re-uploading, it moved end to end.

## 10. Status unreadable inside a closed box

**Problem.** The fault and arming states were only shown on the Mega's tiny onboard LED, which can't be seen once the enclosure is closed.

**Fix.** Two panel LEDs:
- **Green** is hardwired to switched 12 V through 1 kΩ, so it shows power even if the firmware hangs.
- **Red** (D8, 220 Ω) mirrors the state machine. This later made it possible to diagnose a FAULT from a phone video of the blinking pattern.
