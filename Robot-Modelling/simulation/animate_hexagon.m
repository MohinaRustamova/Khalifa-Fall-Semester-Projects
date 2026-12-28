% Animate the joint angles saved by the Simulink model

% Find the logged data
try
    qLog = out.get('q_actual');
catch
    qLog = q_actual;
end

t = qLog.Time;
qData = squeeze(qLog.Data);

% Arrange the data so each column is one set of four joint angles
if size(qData,1) == length(t) && size(qData,2) == 4
    qData = qData';
elseif size(qData,1) ~= 4 || size(qData,2) ~= length(t)
    error('Unexpected q_actual dimensions. Check the To Workspace format.');
end

% Choose frames for the animation
numberOfSamples = length(t);
step = max(1, floor(numberOfSamples/180));
frames = unique([1:step:numberOfSamples, numberOfSamples]);

% Store the brush-tip path
path = zeros(3, length(frames));

figure('Name', 'QArm Mini Hexagon Animation')
ax = axes;

for j = 1:length(frames)
    k = frames(j);
    q = qData(:,k);

    % Calculate the brush-tip position
    T = getTransform(robot, q, 'brush_tip');
    path(:,j) = T(1:3,4);

    % Draw the arm and the path traced so far
    show(robot, q, 'Parent', ax, ...
        'PreservePlot', false, 'Frames', 'off');
    hold(ax, 'on')

    % Show the trace only during the planned drawing interval.
drawTimes = t(frames(1:j));
drawMask = drawTimes >= 4.5 & drawTimes <= 16.5;
drawnPath = path(:,1:j);

plot3(ax, drawnPath(1,drawMask), ...
          drawnPath(2,drawMask), ...
          drawnPath(3,drawMask), ...
    'r-', 'LineWidth', 2);
    axis(ax, [-0.1 0.3 -0.2 0.2 -0.05 0.3])
    daspect(ax, [1 1 1])
    grid(ax, 'on')
    view(ax, 3)
    title(ax, 'Simplified QArm Mini drawing a hexagon')

    drawnow
    pause(0.04)
end
