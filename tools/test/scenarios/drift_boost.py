#!/usr/bin/env python3
"""Holding a drift charges the mini-turbo tier by tier; letting go gives that tier's boost."""
from _common import PAD, TUNING, expect, hold, near, place, run


def drift(server, kart, seconds):
    """Drifts left from top speed for `seconds`, then lets go. Returns (states of the drift, after)."""
    place(server, kart, PAD[0], PAD[1] + 300, yaw=0, speed=TUNING["kart_max_speed"])
    hold(server, kart, 0.3, throttle=1.0)
    # The button hops first; the drift starts when the kart lands.
    states = []
    while not (states and states[-1].drift):
        expect(len(states) < 100, "holding drift and steering never started a drift")
        states += hold(server, kart, server.tick_interval, throttle=1.0, steer=-1.0, drift=True, every=1)
    states += hold(server, kart, seconds, throttle=1.0, steer=-1.0, drift=True, every=1)
    after = hold(server, kart, 0.1, throttle=1.0, every=1)
    return states, after


def body(server, kart):
    top = TUNING["kart_max_speed"]
    # Steering into the drift charges at kart_turbo_charge_max.
    rate = TUNING["kart_turbo_charge_max"]
    states, after = drift(server, kart, TUNING["kart_turbo_tier3_time"] / rate + 0.4)
    expect(states[-1].drift == -1, f"drifting left, but drift is {states[-1].drift}")
    turned = states[-1].yaw - states[20].yaw
    expect(abs((turned + 180) % 360 - 180) > 20 or abs(turned) > 20, "the drift didn't turn the kart")
    start = next(i for i, s in enumerate(states) if s.drift != 0)
    for tier in (1, 2, 3):
        at = next((i - start) * server.tick_interval for i, s in enumerate(states) if s.drift_tier >= tier)
        near(at, TUNING[f"kart_turbo_tier{tier}_time"] / rate, 0.12, f"seconds of drift to tier {tier}")
    expect(states[-1].drift_tier == 3, f"tier {states[-1].drift_tier} after a long drift")
    boost = next((s for s in after if s.boost > 0), None)
    expect(boost is not None, "no boost after letting a tier 3 drift go")
    near(boost.boost, TUNING["kart_turbo_tier3_duration"], 0.05, "tier 3 boost seconds")
    near(boost.boost_scale, TUNING["kart_boost_scale"], 0.01, "boost scale")
    fast = hold(server, kart, 1.2, throttle=1.0)
    near(max(s.kart_speed for s in fast), top * TUNING["kart_boost_scale"], 0.02, "boosted top speed")
    # Turning from here on, to stay on the pad: the boost runs out and the speed comes back down.
    slow = hold(server, kart, 2.0, throttle=1.0, steer=-0.6)
    expect(slow[-1].boost == 0, "the boost never ended")
    expect(top * 0.85 < slow[-1].speed <= top * 1.01, f"{slow[-1].speed:.0f} after the boost, top speed is {top:.0f}")

    # A short drift, let go before tier 1: no boost.
    states, after = drift(server, kart, TUNING["kart_turbo_tier1_time"] / rate * 0.6)
    expect(states[-1].drift_tier == 0, f"tier {states[-1].drift_tier} after a short drift")
    expect(all(s.boost == 0 for s in after), "boost from a drift below tier 1")

    # Tier 1.
    states, after = drift(server, kart, (TUNING["kart_turbo_tier1_time"] + 0.5 * (TUNING["kart_turbo_tier2_time"] - TUNING["kart_turbo_tier1_time"])) / rate)
    expect(states[-1].drift_tier == 1, f"tier {states[-1].drift_tier}, expected 1")
    boost = next((s for s in after if s.boost > 0), None)
    expect(boost is not None, "no boost after a tier 1 drift")
    near(boost.boost, TUNING["kart_turbo_tier1_duration"], 0.12, "tier 1 boost seconds")

    # Too slow to drift.
    place(server, kart, PAD[0], PAD[1], speed=TUNING["kart_drift_min_speed"] * 0.5)
    states = hold(server, kart, 0.3, throttle=0.0, steer=-1.0, drift=True)
    expect(all(s.drift == 0 for s in states[4:]), "drifting below kart_drift_min_speed")
    return "tiers 1-3, boost and no boost"


run("drift_boost", body)
