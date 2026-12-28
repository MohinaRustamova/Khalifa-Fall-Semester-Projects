% Prepare the robot's dynamic properties for Simulink.
% Run create_qarm_mini before this script.
%
% Moving-link values are taken from:
% https://github.com/Daniella1/urdf_files_dataset/blob/main/urdf_files/oems/qarm_quanser/qarm_description/urdf/QARM.urdf
% The URDF describes its mass and inertia values as examples, not measurements.
%
% Assumed link mapping: link1/YAW, link2/BICEP, link3/FOREARM,
% link4/END-EFFECTOR. The link frames are assumed to align; this has not
% been verified. The separate brush_tip properties are also assumed.

% Check that the robot and P1 configuration exist in the workspace.
assert(exist('robot', 'var') == 1, ...
    'Run create_qarm_mini first to create robot.');
assert(exist('qP1', 'var') == 1, ...
    'Run create_qarm_mini first to create qP1.');

% Copy the robot, use column vectors, and set gravity in m/s^2.
robot_dyn = copy(robot);
robot_dyn.DataFormat = 'column';
robot_dyn.Gravity = [0 0 -9.81];

% List the moving links and their masses in kg.
names = {'link1', 'link2', 'link3', 'link4'};
masses = [0.701518504018672; 0.706073338310231; ...
          0.429666921263800; 0.025331269641348];

% Centre-of-mass positions [x y z] in metres, from the URDF frames.
centres = [ ...
   9.37418676855843e-09, -3.48810780368004e-09,  0.115813977186301;
   0.0136584263393359,   -0.234778864037209,    -7.06001931450219e-05;
   0.0372712542033594,    0.155357218514742,     0.000271723941997439;
  -7.14013714436801e-05, -4.06287319420589e-05,  0.0057237846257307];

% Inertia about each centre of mass, in kg*m^2.
% Columns: [Ixx Iyy Izz Iyz Ixz Ixy].
inertiasAtCOM = [ ...
  0.000478980181395404, 0.000450830880977554, ...
  0.000625067532631923, 9.21997569253762e-11, ...
  5.35348095946474e-11, 3.49149750193703e-12;

  0.00242444522090698, 0.000274342515078279, ...
  0.00246773570290634, 1.69726051287685e-06, ...
 -6.26703067273348e-07, 2.42682372909241e-06;

  0.000344487673462402, 0.000149695456153606, ...
  0.000297718151262944, 2.97325983931059e-06, ...
  4.98141800994188e-07, -2.89506781372207e-05;

  2.26806595610621e-06, 2.22929725748166e-06, ...
  4.00602755679902e-06, -5.49899749477752e-09, ...
  1.08626792635935e-08, 7.98741449900658e-09];

% Assign the mass, centre of mass and inertia to each moving link.
for k = 1:numel(names)
    body = getBody(robot_dyn, names{k});
    m = masses(k);
    c = centres(k, :)';
    v = inertiasAtCOM(k, :);

    % Build the inertia matrix from its six components.
    Icom = [v(1), v(6), v(5); ...
            v(6), v(2), v(4); ...
            v(5), v(4), v(3)];

    % Shift the inertia to the body-frame origin.
    Ibody = Icom + m * ((c' * c) * eye(3) - c * c');

    % Store the values in MATLAB's required order.
    body.Mass = m;
    body.CenterOfMass = c';
    body.Inertia = [Ibody(1,1), Ibody(2,2), Ibody(3,3), ...
                    Ibody(2,3), Ibody(1,3), Ibody(1,2)];
end

% Define the brush's assumed mass, dimensions and centre of mass.
brush = getBody(robot_dyn, 'brush_tip');
brushMass = 0.03;
brushSize = [0.008, 0.008, 0.132];
brushCOM = [0, 0, -0.066];
% Calculate the box inertia and shift it to the brush-frame origin.
Icom = diag((brushMass / 12) * ...
    [brushSize(2)^2 + brushSize(3)^2, ...
     brushSize(1)^2 + brushSize(3)^2, ...
     brushSize(1)^2 + brushSize(2)^2]);
Ibody = Icom + brushMass * ...
    (dot(brushCOM, brushCOM) * eye(3) - brushCOM' * brushCOM);
brush.Mass = brushMass;
brush.CenterOfMass = brushCOM;
brush.Inertia = [Ibody(1,1), Ibody(2,2), Ibody(3,3), ...
                 Ibody(2,3), Ibody(1,3), Ibody(1,2)];

% Check the mass-matrix eigenvalues at P1. This is a numerical check,
% not validation of the robot's physical properties.
M = massMatrix(robot_dyn, qP1);
disp('Mass-matrix eigenvalues at P1:')
disp(eig(M))

% Create a 0.1 N test-force matrix along brush-tip Z for output sizing.
% When connected, the Simulink block calculates the force during the run.
fext_test = externalForce(robot_dyn, 'brush_tip', ...
                         [0 0 0 0 0 0.1], qP1);