% Simplified QArm Mini model based on the DH table in the report

robot = rigidBodyTree('DataFormat', 'column');

% DH parameters: [a, alpha, d, theta]
dh = [0                       pi/2   0.1300   0;
    sqrt(0.1240^2+0.0230^2) 0      0        0;
    0.1240                  0      0        0;
    0                       pi/2   0        0];

% Create the four joints and links
parent = robot.BaseName;

for k = 1:4
    body = rigidBody(sprintf('link%d', k));
    joint = rigidBodyJoint(sprintf('joint%d', k), 'revolute');

    setFixedTransform(joint, dh(k,:), 'dh');

    body.Joint = joint;
    % Add simple visual shapes to the arm
    if k == 1
        % Base to shoulder
        shapePose = trvec2tform([0 -0.065 0]);
        addVisual(body, 'Box', [0.02 0.13 0.02], shapePose);

    elseif k == 2 || k == 3
        % Upper arm and forearm
        linkLength = dh(k,1);
        shapePose = trvec2tform([-linkLength/2 0 0]);
        addVisual(body, 'Box', [linkLength 0.018 0.018], shapePose);
    end
    addBody(robot, body, parent);

    parent = body.Name;
end

% Add the fixed brush-tip position
tool = rigidBody('brush_tip');
toolJoint = rigidBodyJoint('brush_fixed', 'fixed');

setFixedTransform(toolJoint, trvec2tform([0 0 0.1320]));

tool.Joint = toolJoint;
brushPose = trvec2tform([0 0 -0.066]);
addVisual(tool, 'Box', [0.008 0.008 0.132], brushPose);
addBody(robot, tool, parent);

% Test the model at P1
qP1 = deg2rad([5.87; 38.73; -77.05; 38.33]);

T = getTransform(robot, qP1, 'brush_tip');

disp('Brush-tip position at P1, in metres:')
disp(T(1:3,4))

% Show the simplified robot at P1
figure
show(robot, qP1)
title('Simplified QArm Mini at P1')

xlim([-0.1 0.3])
ylim([-0.2 0.2])
zlim([-0.05 0.3])