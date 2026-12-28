function q = hexagon_angles(t)
% The output q is a 4-by-1 vector of desired joint angles in radians.
%
% Timeline (s):
%   0-3     home to hover above P1
%   3-4.5   descend to P1
%   4.5-16.5 draw the six hexagon sides
%   16.5-18 lift to hover
%   18-21   return to home
%
% The geometry, XY hexagon and IK convention match the original block.

L1 = 0.1300;
L2 = sqrt(0.1240^2 + 0.0230^2);
L3 = 0.1240;
L4 = 0.1320;

side = 0.040;
xc = 0.160;
yc = 0;
zDraw = 0;
gamma = -pi/2;

% This home point corresponds to [0; pi/2; -pi/2; 0] with
% the project's simplified forward-kinematics convention.
home = [L3, 0, L1 + L2 - L4];
P1 = [xc + side*cos(pi/6), yc + side*sin(pi/6), zDraw];
hover = P1 + [0, 0, 0.030];

% Clamp time so the commanded point stays at home outside the interval.
time = min(max(t, 0), 21);

if time < 3
    A = home;
    B = hover;
    u = time / 3;
elseif time < 4.5
    A = hover;
    B = P1;
    u = (time - 3) / 1.5;
elseif time < 16.5
    drawTime = time - 4.5;
    sideNumber = min(floor(drawTime / 2), 5);
    u = (drawTime - 2*sideNumber) / 2;

    a1 = pi/6 + sideNumber*pi/3;
    a2 = a1 + pi/3;
    A = [xc + side*cos(a1), yc + side*sin(a1), zDraw];
    B = [xc + side*cos(a2), yc + side*sin(a2), zDraw];
elseif time < 18
    A = P1;
    B = hover;
    u = (time - 16.5) / 1.5;
else
    A = hover;
    B = home;
    u = (time - 18) / 3;
end

u = min(max(u, 0), 1);
% Quintic interpolation has zero velocity and acceleration at each endpoint.
s = 10*u^3 - 15*u^4 + 6*u^5;
p = (1-s)*A + s*B;
x = p(1);
y = p(2);
z = p(3);

% Same analytical inverse kinematics and elbow branch as the original.
q1 = atan2(y, x);
r = sqrt(x^2 + y^2);
rw = r - L4*cos(gamma);
zw = z - L1 - L4*sin(gamma);
D = (rw^2 + zw^2 - L2^2 - L3^2)/(2*L2*L3);

% Permit only tiny numerical excursions beyond the reachable range.
if D < -1 - 1e-10 || D > 1 + 1e-10
    error('The desired point is outside the IK workspace.');
end
D = max(-1, min(1, D));

q3 = atan2(-sqrt(1-D^2), D);
q2 = atan2(zw, rw) - atan2(L3*sin(q3), L2 + L3*cos(q3));
q4 = gamma + pi/2 - q2 - q3;
q = [q1; q2; q3; q4];
end
