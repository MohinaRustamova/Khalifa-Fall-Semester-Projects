function [waypoints, initialJoints, initialGripper, moveTime, ...
    settleTime, gripTime, dwellTime, toolPitch] = qarm_mini_waypoints()
%QARM_MINI_WAYPOINTS Editable example for the QArm Mini waypoint controller.
%   Run qarm_mini_validate_trajectory before running the hardware model.
%   This file only defines commands; it does not read or move the robot.
%#codegen

%% 1. Cartesian waypoints and gripper commands
% Each row is [x, y, z, gripper]. XYZ is in METERS, relative to the robot's
% base frame, using the forward-kinematics convention of the original model.
% Gripper is a NORMALIZED command: 0 = open, 1 = closed; intermediate values
% request intermediate closure. This is not an opening distance in meters.
%
% The gripper keeps its previous command while the arm moves. After the arm
% completes its scheduled move and settling pause, it smoothly changes to
% the gripper value in that row. Repeated XYZ rows show a separate grip step.
waypoints = [
    0.10804,  0.03, 0.10, 1.0;   % start above the left vertex, pen up
    0.10804,  0.03, 0.076, 1.0;   % pen down
    0.16000,  0.06, 0.076, 1.0;
    0.21196,  0.03, 0.076, 1.0;
    0.21196, -0.03, 0.076, 1.0;
    0.16000, -0.06, 0.076, 1.0;
    0.10804, -0.03, 0.076, 1.0;
    0.10804,  0.03, 0.076, 1.0;   % close the hexagon
    0.10804,  0.03, 0.10, 1.0];  % pen up  






%% 2. Actual starting configuration: check this before every hardware run
% These are the original quick-start model's zero joint commands, in RADIANS.
% Set them to the robot's actual starting joint angles before running. This
% example has no automatic homing and does not read the actual starting pose.
% Starting with an incorrect value can produce a command jump at t = 0.
initialJoints = [0; pi/2; -pi/2; pi/2]; % [base; shoulder; elbow; wrist]
initialGripper = 1.0;

%% 3. Time allowed for each phase of EACH waypoint (seconds)
% Total time per row is 5 + 1 + 1 + 1 = 8 seconds in this example.
% Increase moveTime to slow the arm. Increase settleTime if more time is
% needed to settle before gripping. The gripper acts on a TIME schedule;
moveTime = 2.0;
settleTime = 0.5;
gripTime = 1.0;
dwellTime = 1.0;

%% 4. Extra orientation choice needed for inverse kinematics
% XYZ alone does not specify all four joint angles. Here the tool pitch is
% fixed for every Cartesian waypoint: -pi/2 means vertically downward.
toolPitch = -pi/2;
end
