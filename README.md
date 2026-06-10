# Kigali Smart Parking Management System

Console-based smart parking system for Kigali City, implemented in **C++** as a **single source file** using **in-memory data structures only** (no database).

## What Does In-Memory Mean?

**In-memory** means all data is stored temporarily in the computer's **RAM** while the program is running, instead of being saved in a database or file.

- Slots, parked vehicles, rates, and transaction history exist only during the session
- Data is fast to access using C++ data structures (`unordered_map`, `vector`)
- When you close the program, **all data is lost** — nothing is written to disk

## Project Files

```
DSA/
├── SmartParkingSystem.cpp   # Complete system (single file)
└── README.md                # This guide
```

## Default Parking Rates (RWF per hour)

| Vehicle Type | Rate |
|--------------|------|
| Motorcycle   | 500  |
| Car          | 1,000 |
| Truck        | 1,500 |

## Billing Rules

- Fees are calculated **only when a vehicle exits**
- Partial hours are charged as **full hours** (ceiling)
  - 15 minutes → 1 hour
  - 1 hour 20 minutes → 2 hours
- Rate updates affect **future exits only**; completed transactions keep their recorded fee
- **Future dates/times are not allowed**

## Data Structures Used

| Structure | Purpose | Why |
|-----------|---------|-----|
| `unordered_map` | Slots by ID | O(1) lookup and status update |
| `unordered_map` | Active vehicles by plate | O(1) duplicate check and exit lookup |
| `unordered_map` | Available slots by type | Fast slot allocation |
| `unordered_map` | Hourly rates | O(1) rate lookup and updates |
| `vector` | Transaction history | Ordered storage for reports |

## OOP Design

- **Encapsulation** — `ParkingSlot`, `ParkingRecord`, `ParkingTransaction` hide internal data
- **Abstraction** — `SmartParkingSystem` exposes a simple API behind the menu
- **Inheritance / Polymorphism** — `Printable` interface with `toString()` overrides

## Compile and Run

### Windows

```bash
cd C:\Users\RCA_USER_13\Desktop\DSA
g++ -std=c++17 -o parking_system SmartParkingSystem.cpp
parking_system.exe
```

### Linux / macOS

```bash
g++ -std=c++17 -o parking_system SmartParkingSystem.cpp
./parking_system
```

## Menu Options

| Option | Action |
|--------|--------|
| 1 | Configure a new parking slot |
| 2 | View all parking slots |
| 3 | View available slots |
| 4 | Register vehicle entry |
| 5 | Register vehicle exit and calculate fee |
| 6 | View currently parked vehicles |
| 7 | View all completed transactions |
| 8 | View history for a specific plate |
| 9 | Daily revenue report (no future dates) |
| 10 | View current parking rates |
| 11 | Update parking rate |
| 12 | Load demo parking slots |
| 13 | Run automated test demonstration |
| 0 | Exit |

## Quick Test

### Automated (recommended)

1. Run the program
2. Choose **13** — runs all test scenarios:
   - Motorcycle 15 min → 1 hour (500 RWF)
   - Car 1h20 → 2 hours (2,000 RWF)
   - Duplicate entry rejection
   - Truck parking and billing
   - Rate update applied to new exits only
   - Future date rejection

### Manual

1. **12** — load demo slots
2. **3** — view available slots
3. **4** — register entry (e.g. `RAB123A`, Car)
4. **6** — confirm vehicle is parked
5. **5** — register exit and view fee
6. **11** — update Car rate, then park and exit another vehicle
7. **7** / **9** — view history and revenue

## Input Validation

Every function in `SmartParkingSystem.cpp` has a comment block explaining its purpose for presentation.

| Area | Validation Rules |
|------|------------------|
| **Menu** | Integer only, range 0–13, max 3 retries |
| **Slot ID** | Not empty, 1–15 chars, letters/digits/hyphen only, unique |
| **Zone** | Not empty, 2–30 chars, letters/digits/spaces only |
| **Vehicle type** | Text input — `Car`, `car`, `CAR` all accepted (Truck, Motorcycle too) |
| **Plate** | 5–10 chars, letters+digits, starts with 2 letters, has 1+ digit |
| **Entry** | No duplicate active plate, slots must exist, matching slot available, no future time |
| **Exit** | Plate must be parked, no double exit, no future time, exit after entry |
| **Rate** | Positive number only, max 100,000 RWF, does not change past transactions |
| **Date report** | YYYY-MM-DD format, valid month/day, no future dates |
| **Stability** | `try-catch` blocks — program never crashes on bad input |
