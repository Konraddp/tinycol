import csv
import random
import sys

rows = int(sys.argv[1]) if len(sys.argv) > 1 else 10_000_000
payment_types = ["Cash", "Card", "Mobile", "Voucher", "Unknown"]

random.seed(42)  # same data on every run, so benchmarks are comparable
with open("data/trips.csv", "w", newline="") as f:
    w = csv.writer(f)
    w.writerow(["fare", "payment_type", "passengers"])
    for _ in range(rows):
        w.writerow([random.randint(3, 200), random.choice(payment_types), random.randint(1, 6)])