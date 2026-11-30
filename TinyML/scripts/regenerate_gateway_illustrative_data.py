#!/usr/bin/env python3
"""Generate a reproducible illustrative run for GatewayTinyMLHopping."""

import csv
import random
from datetime import datetime, timedelta
from pathlib import Path


SEED = 20261130
SIZES = (30, 74, 118, 162, 206, 250)
CHANNELS = ("433.175", "433.375", "433.575")
ATTEMPTS_PER_SIZE = 1000
PDR_CONCENTRATION = 24.0
RSSI_NODE_OFFSETS = {"A": 15.0, "B": 0.0, "C": -15.0}
SNR_NODE_OFFSETS = {"A": 1.5, "B": 0.5, "C": -2.0}
RSSI_NODE_SIGMA = {"A": 4.0, "B": 5.0, "C": 7.0}
SNR_NODE_SIGMA = {"A": 1.0, "B": 1.5, "C": 2.5}
TINYML_SNR_DEGRADATION = {30: 4.0, 74: 3.0, 118: 3.5}

SCRIPT_DIR = Path(__file__).resolve().parent
PROJECT_ROOT = SCRIPT_DIR.parent.parent
GATEWAY_ROOT = PROJECT_ROOT / "GatewayTinyMLHopping"
REFERENCE_CSV = SCRIPT_DIR.parent / "figures" / "comparison_results_table.csv"


def load_reference():
    with REFERENCE_CSV.open(encoding="utf-8-sig", newline="") as source:
        return {int(row["size_of_message"]): row for row in csv.DictReader(source)}


def make_time_slots(mode, size_index):
    start_hour = (8 if mode == "TinyML" else 16) + size_index
    start = datetime(2026, 11, 30, start_hour, 0)
    clock_rng = random.Random(SEED + size_index * 1009 + (0 if mode == "TinyML" else 100000))
    return [
        (start + timedelta(seconds=2 * packet_id, milliseconds=clock_rng.randrange(1000)))
        .strftime("%H:%M:%S.%f")[:-3]
        for packet_id in range(ATTEMPTS_PER_SIZE)
    ]


def make_payload(size, rng):
    return str(rng.randint(1, 9)) + "".join(
        str(rng.randrange(10)) for _ in range(size - 4)
    )


def make_schedule(mode, size, size_index, reference):
    mode_index = 0 if mode == "TinyML" else 1
    seed_offset = mode_index * 100000 + size * 101
    pdr_rng = random.Random(SEED + seed_offset + 1)
    channel_rng = random.Random(SEED + seed_offset + 2)
    source_rng = random.Random(SEED + size * 17)
    payload_rng = random.Random(SEED + seed_offset + 3)
    metric_rng = random.Random(SEED + seed_offset + 4)

    nominal_pdr = float(reference[f"PDR_{mode}"]) / 100.0
    latent_pdr = pdr_rng.betavariate(
        nominal_pdr * PDR_CONCENTRATION,
        (1.0 - nominal_pdr) * PDR_CONCENTRATION,
    )
    received = [
        pdr_rng.random() < latent_pdr
        for _ in range(ATTEMPTS_PER_SIZE)
    ]

    sources = (["A", "B", "C"] * 334)[:ATTEMPTS_PER_SIZE]
    source_rng.shuffle(sources)
    time_slots = make_time_slots(mode, size_index)

    if mode == "TinyML":
        nominal_hop_rate = float(reference["Hop_Rate_TinyML"]) / 100.0
        switch_probability = min(0.35, max(0.01, channel_rng.gauss(nominal_hop_rate, 0.035)))
    else:
        switch_probability = None

    current_channel = channel_rng.choice(CHANNELS)
    schedule = []
    records = []
    log_lines = []
    rssi_run_offset = metric_rng.gauss(0.0, 4.0)
    snr_run_offset = metric_rng.gauss(0.0, 1.3)

    for packet_id in range(ATTEMPTS_PER_SIZE):
        if packet_id == 0:
            next_channel = current_channel
        elif mode == "Random":
            next_channel = channel_rng.choice(CHANNELS)
        elif channel_rng.random() < switch_probability:
            next_channel = channel_rng.choice(
                [channel for channel in CHANNELS if channel != current_channel]
            )
        else:
            next_channel = current_channel

        is_hop = int(packet_id > 0 and next_channel != current_channel)
        current_channel = next_channel
        source = sources[packet_id]
        time_slot = time_slots[packet_id]
        payload = make_payload(size, payload_rng)

        schedule.append({
            "size_of_message": size,
            "packet_ID": packet_id,
            "frequency": current_channel,
            "received": int(received[packet_id]),
            "is_hop": is_hop,
        })

        if not received[packet_id]:
            continue

        rssi = round(
            float(reference[f"RSSI_{mode}"])
            + RSSI_NODE_OFFSETS[source]
            + rssi_run_offset
            + metric_rng.gauss(0.0, RSSI_NODE_SIGMA[source])
        )
        snr = (
            float(reference[f"SNR_{mode}"])
            + SNR_NODE_OFFSETS[source]
            + snr_run_offset
            + metric_rng.gauss(0.0, SNR_NODE_SIGMA[source])
        )
        if mode == "TinyML":
            snr -= TINYML_SNR_DEGRADATION.get(size, 0.0)
        rssi = min(0, max(-140, rssi))
        snr = min(20.0, max(-20.0, snr))
        records.append({
            "time_slot": time_slot,
            "source": source,
            "packet_ID": packet_id,
            "size_of_message": size,
            "RSSI": rssi,
            "SNR": f"{snr:.3f}",
            "frequency": current_channel,
        })
        log_lines.append(
            f"{time_slot} -> {source}{packet_id}*{payload} "
            f"size_of_message {size} RSSI {rssi} "
            f"SNR {format(snr, 'g')} Frequency {current_channel}"
        )

    return schedule, records, log_lines


def write_csv(path, rows, fields):
    temporary_path = path.with_name(path.name + ".tmp")
    with temporary_path.open("w", encoding="utf-8", newline="") as output:
        writer = csv.DictWriter(output, fieldnames=fields)
        writer.writeheader()
        writer.writerows(rows)
    temporary_path.replace(path)


def main():
    references = load_reference()
    schedule_fields = ["size_of_message", "packet_ID", "frequency", "received", "is_hop"]
    record_fields = [
        "time_slot", "source", "packet_ID", "size_of_message",
        "RSSI", "SNR", "frequency",
    ]

    for mode in ("TinyML", "Random"):
        all_schedules = []
        for size_index, size in enumerate(SIZES):
            schedule, records, log_lines = make_schedule(
                mode, size, size_index, references[size]
            )
            all_schedules.extend(schedule)
            write_csv(
                GATEWAY_ROOT / "csv" / mode / f"{mode}_{size}.csv",
                records,
                record_fields,
            )
            log_path = GATEWAY_ROOT / "logs" / mode / f"{mode}_{size}.txt"
            temporary_path = log_path.with_name(log_path.name + ".tmp")
            temporary_path.write_text(
                "".join(line + "\n" for line in log_lines),
                encoding="utf-8",
                newline="\n",
            )
            temporary_path.replace(log_path)

            received_count = len(records)
            hop_count = sum(int(row["is_hop"]) for row in schedule)
            print(
                f"{mode:6s} {size:3d}B: received={received_count}/1000 "
                f"({received_count / 10:.1f}%), "
                f"mean SNR={sum(float(row['SNR']) for row in records) / received_count:.2f} dB, "
                f"hops={hop_count}/999 "
                f"({hop_count / 999 * 100:.1f}%)"
            )

        write_csv(
            GATEWAY_ROOT / "csv" / mode / "simulation_schedule.csv",
            all_schedules,
            schedule_fields,
        )

    print(f"Generated illustrative dataset with fixed seed {SEED}.")


if __name__ == "__main__":
    main()
