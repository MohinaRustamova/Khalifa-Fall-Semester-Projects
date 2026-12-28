function report = qarm_mini_validate_trajectory()
%QARM_MINI_VALIDATE_TRAJECTORY Check the planned commands without hardware.
%   report = qarm_mini_validate_trajectory() samples the complete sequence,
%   checks joint limits and gripper timing, and reconstructs XYZ using the
%   original model's DH matrices. Run this again after changing waypoints.
%
%   This function calls MATLAB code only. It does not simulate the Simulink
%   hardware layer, connect to the robot, or confirm physical arrival.

%% 1. Read the same settings used by the command generator
[waypoints, initialJoints, initialGripper, moveTime, settleTime, ...
    gripTime, dwellTime, toolPitch] = qarm_mini_waypoints();
cycleTime = moveTime + settleTime + gripTime + dwellTime;
numberOfPoints = size(waypoints, 1);
totalTime = numberOfPoints * cycleTime;
lower = [-pi/2; 0; -3*pi/4; 0];
upper = [5*pi/4; pi; 0; 3*pi/4];
positionTolerance = 1e-9; % Meters, for numerical reconstruction only.
commandTolerance = 1e-9;

%% 2. Sample densely and include the exact phase boundaries
% The 0.01-second grid checks intermediate Cartesian points, not only the
% listed endpoints. Exact boundaries catch errors in phase transitions.
% A finite grid cannot prove collision clearance or all continuous-path
% properties; the runtime planner also checks every command it generates.
phaseOffsets = [0, moveTime, moveTime + settleTime, ...
    moveTime + settleTime + gripTime, cycleTime];
boundaries = zeros(1, numberOfPoints * numel(phaseOffsets));
for row = 1:numberOfPoints
    columns = (row - 1) * numel(phaseOffsets) + (1:numel(phaseOffsets));
    boundaries(columns) = (row - 1) * cycleTime + phaseOffsets;
end
time = unique([0:0.01:totalTime, boundaries, totalTime + 1]);
positionCommand = zeros(5, numel(time));
desiredXYZ = zeros(3, numel(time));
phase = zeros(1, numel(time));
waypointIndex = zeros(1, numel(time));
maximumFKError = 0;

for sample = 1:numel(time)
    [command, pwm, xyz, phase(sample), waypointIndex(sample)] = ...
        qarm_mini_trajectory(time(sample));
    assert(isequal(size(command), [5, 1]) && all(isfinite(command)), ...
        'Position commands must be finite five-element columns.');
    assert(isequal(size(pwm), [5, 1]) && all(pwm == 0), ...
        'All PWM commands must remain zero in position mode.');
    assert(all(command(1:4) >= lower & command(1:4) <= upper), ...
        'A sampled joint command exceeds an original-model limit.');
    assert(command(5) >= 0 && command(5) <= 1, ...
        'A sampled gripper command is outside zero to one.');

    reconstructedXYZ = originalModelFK(command(1:4));
    fkError = norm(reconstructedXYZ - xyz);
    maximumFKError = max(maximumFKError, fkError);
    assert(fkError < positionTolerance, ...
        'Independent forward kinematics does not match the planned XYZ.');

    % The first approach intentionally changes the tool orientation. All
    % later samples should retain the chosen fixed pitch.
    if time(sample) >= moveTime
        actualPitch = sum(command(2:4)) - pi/2;
        assert(abs(actualPitch - toolPitch) < commandTolerance, ...
            'The Cartesian trajectory does not retain its chosen pitch.');
    end
    positionCommand(:, sample) = command;
    desiredXYZ(:, sample) = xyz;
end

%% 3. Check each destination and the move/settle/grip/dwell ordering
% Independently use the scheduled arrival command as the arm's stationary
% reference. The gripper must retain its OLD setting through arm movement
% and settling, and only transition during the explicit gripper phase.
for row = 1:numberOfPoints
    startTime = (row - 1) * cycleTime;
    arrivalTime = startTime + moveTime;
    gripStart = arrivalTime + settleTime;
    gripEnd = gripStart + gripTime;
    rowEnd = startTime + cycleTime;
    arrivalCommand = qarm_mini_trajectory(arrivalTime);
    assert(norm(originalModelFK(arrivalCommand(1:4)) ...
        - waypoints(row, 1:3).') < positionTolerance, ...
        'An arrival command does not reach its specified XYZ.');
    if row == 1
        previousGripper = initialGripper;
    else
        previousGripper = waypoints(row - 1, 4);
    end

    beforeGripping = time >= startTime & time <= gripStart;
    assert(all(abs(positionCommand(5, beforeGripping) ...
        - previousGripper) < commandTolerance), ...
        'The gripper changes before arm motion and settling finish.');
    armStationary = time >= arrivalTime & time <= rowEnd;
    stationaryError = positionCommand(1:4, armStationary) ...
        - arrivalCommand(1:4);
    assert(all(abs(stationaryError(:)) < commandTolerance), ...
        'The arm moves during settling, gripper actuation, or dwell.');

    afterGripping = time >= gripEnd & time <= rowEnd;
    assert(all(abs(positionCommand(5, afterGripping) ...
        - waypoints(row, 4)) < commandTolerance), ...
        'The gripper does not attain and hold the row command.');
    duringGripping = time >= gripStart & time <= gripEnd;
    gripValues = positionCommand(5, duringGripping);
    direction = sign(waypoints(row, 4) - previousGripper);
    assert(all(direction * diff(gripValues) >= -commandTolerance), ...
        'The gripper reverses direction during its scheduled transition.');
end

%% 4. Check startup, boundary continuity, and the final indefinite hold
startCommand = qarm_mini_trajectory(0);
assert(max(abs(startCommand - [initialJoints; initialGripper])) ...
    < commandTolerance, 'The first command differs from the declared start.');

% Compare the two sides of every boundary with a tiny time separation.
% Smooth command generation should not introduce a position step there.
epsilonTime = min([1e-6, moveTime, settleTime, gripTime, dwellTime]) / 10;
maximumBoundaryJump = 0;
for boundary = unique(boundaries)
    before = qarm_mini_trajectory(max(0, boundary - epsilonTime));
    after = qarm_mini_trajectory(boundary + epsilonTime);
    jump = max(abs(after - before));
    maximumBoundaryJump = max(maximumBoundaryJump, jump);
    assert(jump < 1e-6, 'A command jumps at a phase or waypoint boundary.');
end

finalCommand = qarm_mini_trajectory(totalTime);
[laterCommand, ~, ~, laterPhase, laterIndex] = ...
    qarm_mini_trajectory(totalTime + 100);
assert(max(abs(laterCommand - finalCommand)) < commandTolerance ...
    && laterPhase == 5 && laterIndex == numberOfPoints, ...
    'The last waypoint is not held after the sequence ends.');

% Invalid times must fail instead of producing an unintended command.
invalidTimes = [-1, NaN, Inf];
for invalidTime = invalidTimes
    rejected = false;
    try
        qarm_mini_trajectory(invalidTime);
    catch
        rejected = true;
    end
    assert(rejected, 'The planner accepted an invalid time input.');
end

%% 5. Return the sampled commands for inspection or optional plotting
report.passed = true;
report.numberOfWaypoints = numberOfPoints;
report.durationSeconds = totalTime;
report.numberOfSamples = numel(time);
report.maximumFKErrorMeters = maximumFKError;
report.maximumBoundaryJump = maximumBoundaryJump;
report.time = time;
report.positionCommand = positionCommand;
report.desiredXYZ = desiredXYZ;
report.phase = phase;
report.waypointIndex = waypointIndex;
fprintf('Trajectory checks passed: %d waypoints, %.1f s, %d samples.\n', ...
    numberOfPoints, totalTime, numel(time));
fprintf('Maximum independent FK error: %.3g m.\n', maximumFKError);
fprintf('Limits, gripper ordering, continuity, and final hold passed.\n');
end

%% Independent forward kinematics: original model's DH matrix chain
function xyz = originalModelFK(q)
% Keeping the full matrix chain here gives a separate check of the planner's
% shorter planar formulas. These dimensions and transformations are copied
% from the original Forward Kinematics MATLAB Function block.
T01 = standardDH(0, pi/2, 0.1300, q(1));
T12 = standardDH(hypot(0.1240, 0.0230), 0, 0, q(2));
T23 = standardDH(0.1240, 0, 0, q(3));
T34 = standardDH(0, pi/2, 0, q(4));
T4e = standardDH(0, 0, 0.1320, 0);
T0e = T01 * T12 * T23 * T34 * T4e;
xyz = T0e(1:3, 4);
end

function T = standardDH(a, alpha, d, theta)
% Standard DH transform: Rz(theta) * Tz(d) * Tx(a) * Rx(alpha).
ct = cos(theta);
st = sin(theta);
ca = cos(alpha);
sa = sin(alpha);
T = [ct, -st*ca,  st*sa, a*ct; ...
     st,  ct*ca, -ct*sa, a*st; ...
      0,     sa,     ca,    d; ...
      0,      0,      0,    1];
end
