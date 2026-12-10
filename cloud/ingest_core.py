EWMA_ALPHA = 0.35


def compute_gate_state(payload: dict, prev_state: dict | None, now_ts: int) -> dict:
    """Applies EWMA smoothing and Little's Law (W = L / lambda) with stall guards."""
    prev = prev_state or {}
    raw_q = max(0.0, float(payload["queue_people_est"]))
    raw_rate = float(payload["people_passed_last_min"])

    turnstile_st = payload.get("turnstile_status", "operational")
    screening_st = payload.get("screening_status", "operational")
    status = (
        "closed" if "closed" in (turnstile_st, screening_st)
        else "degraded" if "degraded" in (turnstile_st, screening_st)
        else "operational"
    )

    prev_q = float(prev.get("queue_people_est", raw_q))
    prev_rate = float(prev.get("service_rate_per_min", raw_rate if raw_rate > 0 else 40.0))

    smooth_q = EWMA_ALPHA * raw_q + (1.0 - EWMA_ALPHA) * prev_q
    clamped_rate = min(max(raw_rate, 0.0), 120.0)
    smooth_rate = EWMA_ALPHA * clamped_rate + (1.0 - EWMA_ALPHA) * prev_rate

    # Little's Law with zero-rate stall guard (§13.4)
    if smooth_rate < 1.0 and smooth_q > 0:
        est_wait_sec = 9999.0
        status = "stalled"
    elif smooth_rate < 1.0:
        est_wait_sec = 0.0
    else:
        est_wait_sec = (smooth_q / smooth_rate) * 60.0

    return {
        "gate_id": str(payload["gate_id"]),
        "cluster": str(payload["cluster"]).upper(),
        "queue_length_cm": float(payload.get("queue_length_cm", 0)),
        "queue_people_est": round(smooth_q, 2),
        "service_rate_per_min": round(smooth_rate, 2),
        "estimated_wait_seconds": round(est_wait_sec, 1),
        "status": status,
        "last_seen": int(payload["timestamp"]),
        "updated_at": now_ts,
    }