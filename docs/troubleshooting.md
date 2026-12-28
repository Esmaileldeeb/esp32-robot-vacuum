# Troubleshooting

| Symptom | Likely cause | Fix |
|:--|:--|:--|
| Board resets when the motors start | The 5 V rail sags | Use a separate 5 V buck converter and add 470–1000 µF. The boot log reports a brownout reset |
| Wi-Fi network never appears | Brownout as Wi-Fi starts, or a password under 8 characters | Check the boot log in the Serial Monitor |
| Upload times out | Auto-boot is not working | Hold **BOOT** as the upload starts, and disconnect the battery |
| Only one wheel turns | Missing ENA or ENB jumper, or a loose motor wire | Run `t` and check the step that fails |
| Motors hum but don't move | PWM too low | Charge the battery, or raise `minl` and `minr` |
| Left wheel twitches at power-up | GPIO 14 pulses during boot | Move IN4 to GPIO 22 and set `PIN_IN4` to 22 |
| Stuck in LIFTED on the floor | Floor level learned while lifted, or a dark or glossy floor | Pause and send `i` with the robot on the floor. Adjust the sensor potentiometers |
| Lifting it does not stop it | Floor sensors mounted too high or too sensitive | Mount them 0.5–1.5 cm above the floor and reduce sensitivity |
| Ultrasonic shows `FAULT` or `--` | No echo pulse | Check 5 V, ground, the divider, and that TRIG and ECHO are not swapped |
| Turns more or less than 90° | Turn rate not calibrated | Follow step 5 of [calibration](calibration.md) |
| Drifts to one side | Motors are not equal | Follow step 2 of [calibration](calibration.md) |
| `TRAPPED` messages | The area is boxed in or cluttered | Clear some space. The robot waits 3 seconds and tries again |
| Serial commands do nothing | Line ending is wrong | Set the Serial Monitor to **Newline** |
| Console shows demo data | The phone left the robot's network | Rejoin `RobotVacuum` and turn off mobile data |
| Manual driving stops by itself | The console was quiet for 2 seconds | Keep the page open and the phone unlocked |
| `nvs_open failed: NOT_FOUND` on first boot | Nothing has been saved yet | Harmless. It goes away after the first `save` |
