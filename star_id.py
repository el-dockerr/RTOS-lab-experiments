"""Lab 8: A mini star tracker. The "lost in space" problem: the satellite does not know
where it is pointing. It only sees points of light and has to find them in the star catalog.
After that, its attitude in space is known.
Run: python3 -m pip install numpy && python3 star_id.py
"""
import numpy as np

rng = np.random.default_rng(7)
ARCSEC = np.deg2rad(1 / 3600)

# 1) Star catalog: unit vectors in the inertial frame (random here, in reality e.g. from Hipparcos)
N = 3000
cat = rng.normal(size=(N, 3))
cat /= np.linalg.norm(cat, axis=1, keepdims=True)

# 2) Precomputed on the ground: all star pairs with angular separation < FOV ("pair catalog")
FOV = np.deg2rad(15)
cosang = np.clip(cat @ cat.T, -1, 1)
ii, jj = np.where(np.triu(cosang > np.cos(FOV), k=1))
pair_ang = np.arccos(cosang[ii, jj])
order = np.argsort(pair_ang)
ii, jj, pair_ang = ii[order], jj[order], pair_ang[order]
print(f"Catalog: {N} stars, {len(pair_ang)} pairs within field-of-view separation")

def pairs_near(angle, tol):
    lo, hi = np.searchsorted(pair_ang, [angle - tol, angle + tol])
    return set(zip(ii[lo:hi], jj[lo:hi])) | set(zip(jj[lo:hi], ii[lo:hi]))  # both directions

def random_rotation():
    q = rng.normal(size=4); q /= np.linalg.norm(q)
    w, x, y, z = q
    return np.array([[1-2*(y*y+z*z), 2*(x*y-w*z),   2*(x*z+w*y)],
                     [2*(x*y+w*z),   1-2*(x*x+z*z), 2*(y*z-w*x)],
                     [2*(x*z-w*y),   2*(y*z+w*x),   1-2*(x*x+y*y)]])

# 3) "True" unknown attitude and the camera image
R_true = random_rotation()                    # inertial -> camera
body = cat @ R_true.T                         # stars in the camera frame
visible = np.where(body[:, 2] > np.cos(FOV / 2))[0]   # camera looks along +z
noise = rng.normal(scale=10 * ARCSEC, size=(len(visible), 3))   # ~10 arcseconds measurement noise
obs = body[visible] + noise
obs /= np.linalg.norm(obs, axis=1, keepdims=True)
print(f"Camera sees {len(obs)} stars (the software does NOT know their names)")

# 4) Triangle method: three observed stars -> three angles -> look up in the pair catalog
def ang(u, v): return np.arccos(np.clip(u @ v, -1, 1))
a, b, c = obs[0], obs[1], obs[2]
tol = 40 * ARCSEC
ab, ac, bc = pairs_near(ang(a, b), tol), pairs_near(ang(a, c), tol), pairs_near(ang(b, c), tol)
solutions = []
for (i, j) in ab:
    for (i2, k) in ac:
        if i2 == i and (j, k) in bc:
            solutions.append((i, j, k))
print(f"Candidates for the triangle: {len(solutions)}")

# 5) Estimate attitude (Wahba problem, solved via SVD / Kabsch) and verify with all stars
def solve_attitude(body_vecs, ref_vecs):
    B = body_vecs.T @ ref_vecs
    U, _, Vt = np.linalg.svd(B)
    d = np.sign(np.linalg.det(U @ Vt))
    return U @ np.diag([1, 1, d]) @ Vt

best = None
for (i, j, k) in solutions:
    R = solve_attitude(obs[:3], cat[[i, j, k]])
    pred = cat @ R.T
    # How many of the remaining observed stars find a catalog match?
    matches = sum(np.max(pred @ o) > np.cos(60 * ARCSEC) for o in obs[3:])
    if best is None or matches > best[0]:
        best = (matches, R, (i, j, k))

matches, R_est, ids = best
ids = tuple(int(x) for x in ids)
print(f"Identified: catalog IDs {ids} (true: {tuple(int(x) for x in visible[:3])}), "
      f"{matches}/{len(obs) - 3} further stars confirm this")

def attitude_error_arcsec(R):
    err = np.arccos(np.clip((np.trace(R @ R_true.T) - 1) / 2, -1, 1))
    return np.rad2deg(err) * 3600

print(f"Attitude error with 3 stars:     {attitude_error_arcsec(R_est):6.1f} arcseconds")

# 6) Refine: match all observed stars to their catalog partner and solve again
pred = cat @ R_est.T
partner = [int(np.argmax(pred @ o)) for o in obs]
R_fine = solve_attitude(obs, cat[partner])
print(f"Attitude error with {len(obs)} stars:    {attitude_error_arcsec(R_fine):6.1f} arcseconds")
