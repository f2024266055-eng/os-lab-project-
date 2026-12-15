from typing import List, Dict, Any


def parse_reference_string(raw_ref: Any) -> List[int]:
    """Accepts either a list of non-negative ints or a comma/space-separated string."""
    if isinstance(raw_ref, list):
        if not raw_ref:
            raise ValueError("reference_string cannot be empty.")
        pages = []
        for item in raw_ref:
            if isinstance(item, bool) or not isinstance(item, int) or item < 0:
                raise ValueError(f"Invalid page number: {item}")
            pages.append(item)
        return pages

    if isinstance(raw_ref, str):
        cleaned = raw_ref.replace(",", " ").split()
        if not cleaned:
            raise ValueError("reference_string cannot be empty.")
        pages = []
        for token in cleaned:
            if not token.isdigit():
                raise ValueError(f"Invalid page token: '{token}'")
            pages.append(int(token))
        return pages

    raise ValueError("reference_string must be a list of integers or a string of integers.")


def simulate_replacement(
    reference_string: Any,
    frame_count: int,
    algorithm: str,
) -> Dict[str, Any]:
    pages = parse_reference_string(reference_string)

    if isinstance(frame_count, bool) or not isinstance(frame_count, int) or frame_count < 1 or frame_count > 64:
        raise ValueError("frame_count must be an integer between 1 and 64.")

    algo = (algorithm or "").strip().upper()
    if algo not in {"FIFO", "LRU", "OPTIMAL", "CLOCK"}:
        raise ValueError("algorithm must be one of: FIFO, LRU, OPTIMAL, CLOCK.")

    frames: List[int] = []
    # For LRU: track most-recently-used order (end = most recent)
    lru_order: List[int] = []
    # For FIFO: queue order of insertion
    fifo_queue: List[int] = []
    # For CLOCK: parallel list of second-chance bits and pointer
    use_bits: List[int] = []
    clock_hand = 0

    snapshots: List[Dict[str, Any]] = []
    page_faults = 0
    page_hits = 0

    for step_idx, page in enumerate(pages):
        is_hit = page in frames

        if is_hit:
            page_hits += 1
            if algo == "LRU":
                lru_order.remove(page)
                lru_order.append(page)
            elif algo == "CLOCK":
                idx = frames.index(page)
                use_bits[idx] = 1
        else:
            page_faults += 1
            if len(frames) < frame_count:
                frames.append(page)
                fifo_queue.append(page)
                lru_order.append(page)
                use_bits.append(1)
                if algo == "CLOCK":
                    clock_hand = len(frames) % frame_count
            else:
                if algo == "FIFO":
                    victim = fifo_queue.pop(0)
                    victim_idx = frames.index(victim)
                    frames[victim_idx] = page
                    fifo_queue.append(page)

                elif algo == "LRU":
                    victim = lru_order.pop(0)
                    victim_idx = frames.index(victim)
                    frames[victim_idx] = page
                    lru_order.append(page)

                elif algo == "OPTIMAL":
                    future_pages = pages[step_idx + 1 :]
                    farthest_dist = -1
                    victim_idx = 0
                    for idx, f_page in enumerate(frames):
                        if f_page not in future_pages:
                            victim_idx = idx
                            break
                        next_use = future_pages.index(f_page)
                        if next_use > farthest_dist:
                            farthest_dist = next_use
                            victim_idx = idx
                    frames[victim_idx] = page

                elif algo == "CLOCK":
                    while True:
                        if use_bits[clock_hand] == 0:
                            frames[clock_hand] = page
                            use_bits[clock_hand] = 1
                            clock_hand = (clock_hand + 1) % frame_count
                            break
                        use_bits[clock_hand] = 0
                        clock_hand = (clock_hand + 1) % frame_count

        snapshots.append({
            "step": step_idx + 1,
            "page": page,
            "hit": is_hit,
            "fault": not is_hit,
            "frames": list(frames),
        })

    total = len(pages)
    hit_ratio = round(page_hits / total, 4) if total > 0 else 0.0

    return {
        "algorithm": algo,
        "frame_count": frame_count,
        "reference_string": pages,
        "total_references": total,
        "page_faults": page_faults,
        "page_hits": page_hits,
        "hit_ratio": hit_ratio,
        "snapshots": snapshots,
      }
