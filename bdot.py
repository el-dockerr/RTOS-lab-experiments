"""Lab 9: B-dot detumbling. After separation from the launcher, a satellite tumbles.
Using a magnetometer (measures Earth's magnetic field) and magnetorquers (coils) it slows itself down.
Law: m = -k * dB/dt   (dipole moment opposing the change of the measured field)
Run: python3 bdot.py   (takes approx. 10-30 seconds)
"""
import numpy as np

I = np.diag([0.035, 0.040, 0.010])     # inertia tensor of a 3U CubeSat [kg m^2]
I_inv = np.linalg.inv(I)
B0 = 3e-5                              # field strength in LEO, approx. 30 microtesla
n = 2 * np.pi / 5700                   # orbit rate for a ~95 min orbital period
k = 5e4                                # controller gain
m_max = 0.2                            # max. dipole moment of the coils [A m^2]
dt = 0.5                               # controller rate 2 Hz

def B_inertial(t):
    """Heavily simplified dipole field along a polar orbit."""
    u = n * t
    return B0 * np.array([2 * np.sin(u), 0.0, np.cos(u)]) / np.sqrt(1 + 3 * np.sin(u) ** 2)

def quat_to_dcm(q):   # q = [w, x, y, z], Inertial -> Body
    w, x, y, z = q
    return np.array([[1-2*(y*y+z*z), 2*(x*y+w*z),   2*(x*z-w*y)],
                     [2*(x*y-w*z),   1-2*(x*x+z*z), 2*(y*z+w*x)],
                     [2*(x*z+w*y),   2*(y*z-w*x),   1-2*(x*x+y*y)]])

def quat_derivative(q, w):
    wx, wy, wz = w
    Omega = np.array([[0, -wx, -wy, -wz], [wx, 0, wz, -wy], [wy, -wz, 0, wx], [wz, wy, -wx, 0]])
    return 0.5 * Omega @ q

def derivatives(state, torque):
    """State = quaternion (4) + angular rate (3). Euler equations of the rigid body."""
    q, w = state[:4], state[4:]
    w_dot = I_inv @ (torque - np.cross(w, I @ w))
    return np.concatenate([quat_derivative(q, w), w_dot])

def rk4_step(state, torque, h):
    """4th-order Runge-Kutta. A simple Euler method would 'invent' energy here
    and make the simulation blow up - a classic beginner's mistake!"""
    k1 = derivatives(state, torque)
    k2 = derivatives(state + h / 2 * k1, torque)
    k3 = derivatives(state + h / 2 * k2, torque)
    k4 = derivatives(state + h * k3, torque)
    new = state + h / 6 * (k1 + 2 * k2 + 2 * k3 + k4)
    new[:4] /= np.linalg.norm(new[:4])
    return new

state = np.concatenate([[1.0, 0, 0, 0], np.deg2rad([8.0, -6.0, 10.0])])   # initial tumbling
b_prev = quat_to_dcm(state[:4]) @ B_inertial(0)
SUBSTEPS = 5                                     # physics 10 Hz, controller 2 Hz

print(f"{'Time [min]':>10}  {'|omega| [deg/s]':>16}")
for step in range(int(2 * 5700 / dt)):           # two orbits
    t = step * dt
    b = quat_to_dcm(state[:4]) @ B_inertial(t)   # "magnetometer measurement" in the body frame
    b_dot = (b - b_prev) / dt                    # numerical derivative
    b_prev = b
    m = np.clip(-k * b_dot, -m_max, m_max)       # B-dot law with coil saturation
    torque = np.cross(m, b)                      # held constant until the next controller step
    for _ in range(SUBSTEPS):
        state = rk4_step(state, torque, dt / SUBSTEPS)
    if step % int(900 / dt) == 0:
        print(f"{t / 60:10.0f}  {np.rad2deg(np.linalg.norm(state[4:])):16.3f}")
print(f"{'End':>10}  {np.rad2deg(np.linalg.norm(state[4:])):16.3f}  (target: below approx. 0.5 deg/s)")
