# Calibration

The robot has no wheel encoders, so every move is timed. Calibrate on the floor it will clean, with the battery around half charge.

Keep the robot on the floor for the driving tests, because lifting it cuts the motors. Pause it with `p` first, and finish with `save`.

## 1. Wheels

Run `t`. Each wheel turns alone, forward then back: left first, then right. For this test, rest the chassis on a box so the wheels are free and the floor sensors still see a surface.

- Wrong wheel moves first: change `MOTORS_SWAPPED`
- A wheel turns the wrong way: change `LEFT_MOTOR_INVERTED` or `RIGHT_MOTOR_INVERTED`

## 2. Straight line

Run `c` along a strip of tape. If the robot drifts, use `+` or `-` to raise or lower the right wheel's power by 2%, or set `triml` and `trimr` directly.

## 3. Distance

Run `c` (2000 ms) and measure the distance `D` in centimetres.

```text
mspcm = (2000 − mcomp) / D
```

Example: with `mcomp` 50 and 48 cm driven, `(2000 − 50) / 48 = 40.63`, so send `set mspcm 40.63`.

## 4. The 3 cm step

Run `f` five times and average the distance `A`.

```text
new mcomp = old mcomp + (3 − A) × mspcm
```

## 5. Turns

Run `l 360`, note the time it prints, and measure the angle it really turned. Repeat with `r 360`.

```text
degl = (printed time − tcomp) / actual angle
```

Use `set degl` for left turns and `set degr` for right turns.

## 6. Lane width (zigzag only)

```text
lane = opening width × (1 − overlap)
```

Example: a 22 cm opening with 10% overlap gives `set lane 19.8`. The allowed range is 5 to 60 cm.

## Parameters

| Name | Meaning |
|:--|:--|
| `mspcm` | Milliseconds per centimetre |
| `mcomp` | Extra milliseconds added to each straight move |
| `degl`, `degr` | Milliseconds per degree, left and right |
| `tcomp` | Extra milliseconds added to each turn |
| `triml`, `trimr` | Wheel power multipliers |
| `minl`, `minr` | Minimum PWM for each wheel |
| `lane` | Zigzag lane width in centimetres |
| `speed` | Forward driving PWM, 90 to 255 |

Battery voltage and floor type both affect timed moves, so expect some error even after calibration.
