"""Lab 3: Is my task set schedulable? Rate-monotonic test and response-time analysis.
Run: python3 rta.py
"""
import math

def rm_bound(n):
    """Liu & Layland (1973): up to this utilization, RMS is guaranteed to be schedulable."""
    return n * (2 ** (1 / n) - 1)

def response_times(tasks):
    """tasks: list of (name, C = WCET in ms, T = period in ms), deadline = period.
    Rate-monotonic priority: shorter period = higher priority."""
    tasks = sorted(tasks, key=lambda t: t[2])
    results = []
    for i, (name, c, t) in enumerate(tasks):
        r = c
        while True:
            # Interference: how often can higher-priority tasks preempt me within my window?
            interference = sum(math.ceil(r / tj) * cj for _, cj, tj in tasks[:i])
            r_next = c + interference
            if r_next == r or r_next > t:
                r = r_next
                break
            r = r_next
        results.append((name, c, t, r, r <= t))
    return results

def report(title, tasks):
    u = sum(c / t for _, c, t in tasks)
    print(f"\n--- {title} ---")
    print(f"Utilization U = {u:.3f}, RM bound for n={len(tasks)}: {rm_bound(len(tasks)):.3f}")
    if u > 1:
        verdict = "U > 1: impossible on a single core, no matter which scheduler"
    elif u <= rm_bound(len(tasks)):
        verdict = "guaranteed OK"
    else:
        verdict = "inconclusive, exact analysis needed"
    print("  -> Quick test:", verdict)
    print(f"  {'Task':<14}{'C':>6}{'T':>7}{'R':>7}  Deadline")
    for name, c, t, r, ok in response_times(tasks):
        print(f"  {name:<14}{c:>6}{t:>7}{r:>7}  {'met' if ok else 'MISSED'}")

aocs = [("AOCS-Control", 20, 100), ("Telemetry", 40, 250), ("Payload-Ctrl", 300, 1000)]
report("Example 1: typical satellite", aocs)

heavy = [("AOCS-Control", 30, 100), ("Telemetry", 90, 250), ("Payload-Ctrl", 300, 1000)]
report("Example 2: bound exceeded, but still OK?", heavy)

broken = [("AOCS-Control", 40, 100), ("Telemetry", 110, 250), ("Payload-Ctrl", 300, 1000)]
report("Example 3: truly overloaded", broken)
