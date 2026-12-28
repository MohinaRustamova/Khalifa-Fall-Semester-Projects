function [positionCommand, pwmCommand, desiredXYZ, phase, waypointIndex] = ...
    qarm_mini_trajectory(t)
%QARM_MINI_TRAJECTORY Generate five position commands from a waypoint table.
%   positionCommand = [base; shoulder; elbow; wrist; gripper]. The four joint
%   angles are RADIANS; gripper is normalized (0 open, 1 closed).
%   pwmCommand is a five-element zero vector: position control is retained.
%   desiredXYZ is the expected tool-tip position in meters.
%   phase: 1 move, 2 settle, 3 gripper action, 4 dwell, 5 finished/hold.
%   waypointIndex is the row currently being executed (one based).

% This stateless function uses simulation time only, so restarting at t = 0
% restarts the sequence. It is suitable for a MATLAB Function block and can
% also be called directly from MATLAB for plotting without any hardware.

%% 1. Read and check the editable settings
[waypoints, initialJoints, initialGripper, moveTime, settleTime, ...
    gripTime, dwellTime, toolPitch] = qarm_mini_waypoints();

assert(isfinite(t) && t >= 0, 'Time must be finite and nonnegative.');
assert(size(waypoints, 1) >= 1 && size(waypoints, 2) == 4, ...
    'The waypoint table must have four columns.');
assert(all(isfinite(waypoints(:))), 'Waypoints must be finite.');
assert(all(waypoints(:, 4) >= 0 & waypoints(:, 4) <= 1), ...
    'Gripper commands must lie between zero and one.');
assert(all(isfinite(initialJoints)) && isfinite(initialGripper), ...
    'Starting commands must be finite.');
assert(initialGripper >= 0 && initialGripper <= 1, ...
    'The starting gripper command must lie between zero and one.');
assert(isfinite(toolPitch), 'Tool pitch must be finite.');
assert(isfinite(moveTime) && moveTime > 0 && ...
    isfinite(settleTime) && settleTime > 0 && ...
    isfinite(gripTime) && gripTime > 0 && ...
    isfinite(dwellTime) && dwellTime > 0, ...
    'All phase durations must be finite and positive.');
checkJointLimits(initialJoints);

%% 2. Solve inverse kinematics for every waypoint
% The negative-elbow branch matches the allowed elbow range of the original
% model. Every waypoint must be reachable AND satisfy all four joint limits.
numberOfPoints = size(waypoints, 1);
jointWaypoints = zeros(4, numberOfPoints);
previousBase = initialJoints(1);
for k = 1:numberOfPoints
    q = inverseKinematics(waypoints(k, 1:3).', toolPitch, previousBase);
    jointWaypoints(:, k) = q;
    previousBase = q(1);
end

%% 3. Select the active waypoint and phase using simulation time
% Every row uses the same four phases. After the last row, hold its final
% joint and gripper commands indefinitely; there is no automatic repeat.
cycleTime = moveTime + settleTime + gripTime + dwellTime;
totalTime = numberOfPoints * cycleTime;
pwmCommand = zeros(5, 1);

if t >= totalTime
    positionCommand = [jointWaypoints(:, numberOfPoints); ...
        waypoints(numberOfPoints, 4)];
    desiredXYZ = waypoints(numberOfPoints, 1:3).';
    phase = 5.0;
    waypointIndex = double(numberOfPoints);
    return;
end

index = floor(t / cycleTime) + 1;
waypointIndex = double(index);
localTime = t - (index - 1) * cycleTime;
qTarget = jointWaypoints(:, index);
xyzTarget = waypoints(index, 1:3).';
gripperTarget = waypoints(index, 4);

if index == 1
    qStart = initialJoints;
    xyzStart = forwardKinematics(initialJoints);
    gripperStart = initialGripper;
else
    qStart = jointWaypoints(:, index - 1);
    xyzStart = waypoints(index - 1, 1:3).';
    gripperStart = waypoints(index - 1, 4);
end

%% 4. Arm motion: a quintic polynomial with gentle endpoints
% s(u) = 10*u^3 - 15*u^4 + 6*u^5, with 0 <= u <= 1.
% s goes from zero to one with zero first and second derivatives at both
% ends. This produces a smooth position command rather than a step.
%
% First approach: interpolate joint angles. The original all-zero home is a
% fully extended Cartesian singularity, so a joint-space approach avoids
% inverting that singular pose. This first tool-tip path is generally curved.
%
% Later approaches: interpolate XYZ along a straight line, then solve IK at
% every sample. Thus these paths are straight in Cartesian space. Joint-limit
% and reachability checks apply to intermediate points as well as endpoints.
if localTime < moveTime
    s = quinticBlend(localTime / moveTime);
    if index == 1
        qCommand = qStart + s * (qTarget - qStart);
        desiredXYZ = forwardKinematics(qCommand);
    else
        desiredXYZ = xyzStart + s * (xyzTarget - xyzStart);
        qCommand = inverseKinematics(desiredXYZ, toolPitch, qStart(1));
    end
    gripperCommand = gripperStart;
    phase = 1.0;

%% 5. Settle, actuate the gripper, then pause before the next waypoint
% Arrival here means the PLANNED move has finished. The robot's measured
% position is not used to decide when to grip. Choose timings that allow the
% physical arm to settle; this example does not detect obstacles or contact.
elseif localTime < moveTime + settleTime
    qCommand = qTarget;
    desiredXYZ = xyzTarget;
    gripperCommand = gripperStart;
    phase = 2.0;
elseif localTime < moveTime + settleTime + gripTime
    qCommand = qTarget;
    desiredXYZ = xyzTarget;
    gripProgress = (localTime - moveTime - settleTime) / gripTime;
    s = quinticBlend(gripProgress);
    gripperCommand = gripperStart + s * (gripperTarget - gripperStart);
    phase = 3.0;
else
    qCommand = qTarget;
    desiredXYZ = xyzTarget;
    gripperCommand = gripperTarget;
    phase = 4.0;
end

%% 6. Assemble the vectors expected by the unchanged QArm Mini subsystem
checkJointLimits(qCommand);
positionCommand = [qCommand; gripperCommand];
end

%% Helper A. Quintic interpolation from zero to one
function s = quinticBlend(u)
% The clamp only protects time arithmetic at phase boundaries.
u = min(max(u, 0.0), 1.0);
s = 10*u^3 - 15*u^4 + 6*u^5;
end

%% Helper B. Analytic inverse kinematics for a chosen tool pitch
function q = inverseKinematics(xyz, pitch, previousBase)
% Dimensions and angle conventions come directly from the Forward Kinematics
% MATLAB Function block in qarm_mini_quick_start.slx.
L1 = 0.1300;
upperArm = sqrt(0.1240^2 + 0.0230^2);
forearm = 0.1240;
toolLength = 0.1320;

% The base rotates the planar arm toward the requested XY point. At the base
% axis, atan2 cannot define a unique base direction, so reject that case.
radius = hypot(xyz(1), xyz(2));
assert(radius > 1e-6, 'The Cartesian path crosses the base-axis singularity.');
principalBase = atan2(xyz(2), xyz(1));

% Choose an equivalent base angle inside the original limits and closest to
% the previous base command. This handles the atan2 wrap at +/- pi.
baseCandidates = [principalBase; principalBase + 2*pi; principalBase - 2*pi];
base = 0.0;
bestDistance = inf;
foundBase = false;
for j = 1:3
    candidate = baseCandidates(j);
    if candidate >= -pi/2 && candidate <= 5*pi/4
        distance = abs(candidate - previousBase);
        if distance < bestDistance
            base = candidate;
            bestDistance = distance;
            foundBase = true;
        end
    end
end
assert(foundBase, 'The requested base angle is outside its allowed range.');

% Subtract the tool offset to obtain the two-link wrist-center problem.
wristRadius = radius - toolLength*cos(pitch);
wristHeight = xyz(3) - L1 - toolLength*sin(pitch);
cosElbow = (wristRadius^2 + wristHeight^2 - upperArm^2 - forearm^2) ...
    / (2*upperArm*forearm);
assert(cosElbow >= -1-1e-10 && cosElbow <= 1+1e-10, ...
    'A Cartesian point is outside the geometrically reachable workspace.');
cosElbow = min(max(cosElbow, -1.0), 1.0); % Roundoff protection only.

% The cosine rule gives the elbow. Two atan2 terms give the shoulder.
elbow = -acos(cosElbow);
shoulder = atan2(wristHeight, wristRadius) ...
    - atan2(forearm*sin(elbow), upperArm + forearm*cos(elbow));
wrist = pitch + pi/2 - shoulder - elbow;
q = [base; shoulder; elbow; wrist];
checkJointLimits(q);
end

%% Helper C. Joint limits copied from the original Hardware Layer
function checkJointLimits(q)
lower = [-pi/2; 0; -3*pi/4; 0];
upper = [5*pi/4; pi; 0; 3*pi/4];
assert(all(q >= lower & q <= upper), ...
    'A joint command exceeds a limit; change the waypoint or tool pitch.');
end

%% Helper D. Forward kinematics for the expected startup tool-tip position
function xyz = forwardKinematics(q)
% This is the planar form of the original model's DH transformations.
L1 = 0.1300;
upperArm = sqrt(0.1240^2 + 0.0230^2);
forearm = 0.1240;
toolLength = 0.1320;
pitch = q(2) + q(3) + q(4) - pi/2;
radius = upperArm*cos(q(2)) + forearm*cos(q(2) + q(3)) ...
    + toolLength*cos(pitch);
height = L1 + upperArm*sin(q(2)) + forearm*sin(q(2) + q(3)) ...
    + toolLength*sin(pitch);
xyz = [radius*cos(q(1)); radius*sin(q(1)); height];
end
