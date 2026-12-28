# Drawing a Hexagon with the Quanser QArm Mini

**ROBO 303 Robot Modelling · Khalifa University, Fall 2026**

**Team:** Afra Al Ali, Mohina Rustamova, Meera Alobeidli, Hajar Binamro

We made a four-joint robot arm draw a regular hexagon with 60 mm sides, using a marker held in its gripper. We modelled the arm, solved its kinematics by hand, simulated it with dynamics and control, and then ran the drawing on the real robot.

![The QArm Mini drawing a hexagon on a whiteboard, 6x speed](media/hardware_drawing.gif)

*The real robot at 6x speed. [Full video](media/hardware_drawing.mp4)*

## Results

- **Kinematics:** our hand calculation matched the MATLAB model supplied with the robot. All nine waypoints are inside the joint limits.
- **Simulation:** joint errors stayed below 0.4°, and the shoulder needed the most torque, about 3.3 N·m. These are model estimates based on assumed masses and inertias.
- **Hardware:** the robot drew a closed, clearly hexagonal shape. Some edges are not exactly straight and the corners are slightly rounded.

## How it works

1. **Model:** describe the arm with Denavit-Hartenberg (DH) parameters and derive the forward kinematics.
2. **Solve:** find the joint angles for each corner with closed-form inverse kinematics, keeping the pen pointing straight down.
3. **Simulate:** track the path in Simulink with PID control and gravity compensation.
4. **Draw:** send time-based waypoints to the robot. Quintic blending makes each move start and stop smoothly, and the pen follows straight lines between corners.

| Corner | x (m) | y (m) | q1 (°) | q2 (°) | q3 (°) | q4 (°) |
|---|---|---|---|---|---|---|
| P1 | 0.10804 | 0.030 | 15.52 | 90.98 | -113.81 | 22.82 |
| P2 | 0.16000 | 0.060 | 20.56 | 65.43 | -82.65 | 17.21 |
| P3 | 0.21196 | 0.030 | 8.06 | 44.16 | -48.73 | 4.56 |
| P4 | 0.21196 | -0.030 | -8.06 | 44.16 | -48.73 | 4.56 |
| P5 | 0.16000 | -0.060 | -20.56 | 65.43 | -82.65 | 17.21 |
| P6 | 0.10804 | -0.030 | -15.52 | 90.98 | -113.81 | 22.82 |

## Files

| File | What it is |
|---|---|
| `hardware/qarm_mini_waypoints.m` | the nine waypoints, gripper commands and timing |
| `hardware/qarm_mini_trajectory.m` | turns the waypoints into joint commands, with inverse kinematics and joint-limit checks |
| `hardware/qarm_mini_validate_trajectory.m` | checks the whole trajectory without the robot |
| `simulation/create_qarm_mini.m` | builds the arm as a rigid-body tree |
| `simulation/prepare_dynamics.m` | adds masses, inertias and a small pen contact force |
| `simulation/hexagon_angles.m` | desired joint angles over time, used inside the Simulink model |
| `simulation/animate_hexagon.m` | animates the logged joint angles |
| [`media/simulation_animation.mp4`](media/simulation_animation.mp4) | simulation animation |
| [`reports/project_report.pdf`](reports/project_report.pdf) | full report |
| [`reports/presentation_slides.pdf`](reports/presentation_slides.pdf) | presentation slides |

**Note on the simulation files:** `hexagon_angles.m`, the test pose in `create_qarm_mini.m` and the animation come from an earlier version that draws a smaller hexagon with 40 mm sides at z = 0. The results in the report use the final 60 mm hexagon at z = 0.076 m.

**Simulink models:** these are not included, because they contain blocks and code supplied by Quanser.

## Try it

You can check the trajectory without the robot. In MATLAB, from the `hardware` folder:

```matlab
report = qarm_mini_validate_trajectory();
```

It checks the joint limits, timing and positions for all nine waypoints (40.5 s). The simulation scripts also need Robotics System Toolbox. `animate_hexagon.m` needs the `q_actual` data logged by the Simulink model.

> **Safety:** `qarm_mini_waypoints.m` assumes a fixed starting pose. Check that it matches the real arm before running it on hardware, or the arm may jump at the start.

## Credits

- DH parameters and the reference forward-kinematics model: Quanser QArm Mini resources.
- Link masses and inertias: the QArm URDF in [Daniella1/urdf_files_dataset](https://github.com/Daniella1/urdf_files_dataset), where they are given as example values.

[Back to all courses](../README.md)
