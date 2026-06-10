/*
 * =============================================================================
 * KIGALI SMART PARKING MANAGEMENT SYSTEM
 * Single-file C++ solution — in-memory storage only (no database, no files)
 *
 * In-memory means all data lives temporarily in RAM while the program runs.
 * When the program closes, slots, parked vehicles, and history are lost.
 * =============================================================================
 *
 * DSA choices:
 *   unordered_map  -> O(1) slot lookup, active vehicle lookup, rate lookup
 *   vector         -> available slot IDs per type, transaction history traversal
 *
 * OOP: encapsulation (entity classes), abstraction (SmartParkingSystem facade),
 *      inheritance + polymorphism (Printable interface)
 */

#include <algorithm>
#include <chrono>
#include <cctype>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

// Maximum retries per input prompt — prevents endless validation loops
const int MAX_INPUT_ATTEMPTS = 3;

// Maximum allowed hourly parking rate (prevents unrealistic values)
const double MAX_HOURLY_RATE = 100000.0;

// =============================================================================
// ENUMS — fixed categories used across the whole system
// =============================================================================

enum class VehicleType { Motorcycle, Car, Truck };
enum class SlotStatus { Available, Occupied };

/*
 * Function: vehicleTypeToString
 * Purpose:  Converts VehicleType enum to readable text for display/reports.
 * Returns:  String name such as "Car", "Truck", or "Motorcycle".
 */
std::string vehicleTypeToString(VehicleType type) {
    switch (type) {
        case VehicleType::Motorcycle: return "Motorcycle";
        case VehicleType::Car:        return "Car";
        case VehicleType::Truck:        return "Truck";
    }
    return "Unknown";
}

/*
 * Function: slotStatusToString
 * Purpose:  Converts SlotStatus enum to "Available" or "Occupied".
 * Returns:  Human-readable slot status text.
 */
std::string slotStatusToString(SlotStatus status) {
    return status == SlotStatus::Available ? "Available" : "Occupied";
}

/*
 * Function: trimString
 * Purpose:  Removes leading and trailing spaces from user input.
 * Used by:   All text validators before checking content.
 */
std::string trimString(const std::string& value) {
    size_t start = 0;
    while (start < value.size() &&
           std::isspace(static_cast<unsigned char>(value[start]))) {
        ++start;
    }
    size_t end = value.size();
    while (end > start && std::isspace(static_cast<unsigned char>(value[end - 1]))) {
        --end;
    }
    return value.substr(start, end - start);
}

/*
 * Function: toLowerString
 * Purpose:  Converts text to lowercase for case-insensitive comparisons.
 * Example:  "CAR", "Car", and "car" all become "car".
 */
std::string toLowerString(const std::string& value) {
    std::string result;
    result.reserve(value.size());
    for (char ch : value) {
        result += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return result;
}

/*
 * Function: normalizePlate
 * Purpose:  Standardizes plate numbers — removes spaces and uppercases letters.
 * Example:  "rab 123 a" becomes "RAB123A".
 */
std::string normalizePlate(const std::string& plate) {
    std::string result;
    for (char ch : plate) {
        if (!std::isspace(static_cast<unsigned char>(ch))) {
            result += static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        }
    }
    return result;
}

/*
 * Function: parseVehicleTypeFromText
 * Purpose:  Reads vehicle type from text input (not numbers).
 * Validates: Only Car, Truck, or Motorcycle (case-insensitive).
 * Returns:    true if valid type was parsed, false otherwise.
 */
bool parseVehicleTypeFromText(const std::string& input, VehicleType& type) {
    std::string key = toLowerString(trimString(input));

    if (key == "car") {
        type = VehicleType::Car;
        return true;
    }
    if (key == "truck") {
        type = VehicleType::Truck;
        return true;
    }
    if (key == "motorcycle" || key == "bike") {
        type = VehicleType::Motorcycle;
        return true;
    }
    return false;
}

/*
 * Function: isValidSlotId
 * Purpose:  Validates parking slot ID before storing in unordered_map.
 * Rules:    Not empty, 1-15 chars, letters/digits/hyphen only.
 */
bool isValidSlotId(const std::string& rawSlotId, std::string& cleanedSlotId,
                   std::string& errorMessage) {
    cleanedSlotId = trimString(rawSlotId);

    if (cleanedSlotId.empty()) {
        errorMessage = "Slot ID must not be empty.";
        return false;
    }
    if (cleanedSlotId.length() > 15) {
        errorMessage = "Slot ID must not exceed 15 characters.";
        return false;
    }

    for (char ch : cleanedSlotId) {
        if (!std::isalnum(static_cast<unsigned char>(ch)) && ch != '-') {
            errorMessage = "Slot ID may only contain letters, digits, or hyphen (-).";
            return false;
        }
    }

    errorMessage.clear();
    return true;
}

/*
 * Function: isValidZone
 * Purpose:  Validates zone/location name for a parking slot.
 * Rules:    Not empty, 2-30 chars, letters/digits/spaces only.
 */
bool isValidZone(const std::string& rawZone, std::string& cleanedZone,
                 std::string& errorMessage) {
    cleanedZone = trimString(rawZone);

    if (cleanedZone.empty()) {
        errorMessage = "Zone name must not be empty.";
        return false;
    }
    if (cleanedZone.length() < 2) {
        errorMessage = "Zone name must be at least 2 characters.";
        return false;
    }
    if (cleanedZone.length() > 30) {
        errorMessage = "Zone name must not exceed 30 characters.";
        return false;
    }

    for (char ch : cleanedZone) {
        if (!std::isalnum(static_cast<unsigned char>(ch)) &&
            !std::isspace(static_cast<unsigned char>(ch))) {
            errorMessage = "Zone may only contain letters, digits, and spaces.";
            return false;
        }
    }

    errorMessage.clear();
    return true;
}

/*
 * Function: isValidPlateFormat
 * Purpose:  Validates Rwanda-style plate numbers before entry/exit/history.
 * Rules:    5-10 chars, letters+digits, starts with 2 letters, has 1+ digit.
 * Example:  RAB123A, RAD202C
 */
bool isValidPlateFormat(const std::string& rawPlate, std::string& normalizedPlate,
                        std::string& errorMessage) {
    normalizedPlate = normalizePlate(rawPlate);

    if (normalizedPlate.empty()) {
        errorMessage = "Vehicle plate number must not be empty.";
        return false;
    }
    if (normalizedPlate.length() < 5 || normalizedPlate.length() > 10) {
        errorMessage = "Plate number must be 5-10 characters (e.g., RAB123A, RAD202C).";
        return false;
    }

    int letterCount = 0;
    int digitCount = 0;

    for (char ch : normalizedPlate) {
        if (std::isalpha(static_cast<unsigned char>(ch))) {
            ++letterCount;
        } else if (std::isdigit(static_cast<unsigned char>(ch))) {
            ++digitCount;
        } else {
            errorMessage = "Plate number may only contain letters and digits.";
            return false;
        }
    }

    if (letterCount < 2) {
        errorMessage = "Plate must contain at least 2 letters (e.g., RAB123A).";
        return false;
    }
    if (digitCount < 1) {
        errorMessage = "Plate must contain at least 1 digit (e.g., RAB123A).";
        return false;
    }
    if (!std::isalpha(static_cast<unsigned char>(normalizedPlate[0])) ||
        !std::isalpha(static_cast<unsigned char>(normalizedPlate[1]))) {
        errorMessage = "Plate must start with letters (e.g., RAB123A).";
        return false;
    }

    errorMessage.clear();
    return true;
}

// =============================================================================
// TIME HELPERS — duration, formatting, and future-date protection
// =============================================================================

/*
 * Function: nowTime
 * Purpose:  Returns the current system date and time.
 * Used by:   Entry, exit, and future-date validation.
 */
std::chrono::system_clock::time_point nowTime() {
    return std::chrono::system_clock::now();
}

/*
 * Function: toLocalTime
 * Purpose:  Converts system time to local calendar time safely.
 * Returns:  true on success, false if conversion fails.
 */
bool toLocalTime(std::time_t time, std::tm& out) {
#if defined(_MSC_VER)
    return localtime_s(&out, &time) == 0;
#else
    std::tm* tmPtr = std::localtime(&time);
    if (tmPtr == nullptr) {
        return false;
    }
    out = *tmPtr;
    return true;
#endif
}

/*
 * Function: formatTimePoint
 * Purpose:  Formats a full timestamp for display on screen.
 * Returns:  String like "2026-06-10 09:32:14".
 */
std::string formatTimePoint(const std::chrono::system_clock::time_point& tp) {
    std::time_t time = std::chrono::system_clock::to_time_t(tp);
    std::tm localTime{};
    if (!toLocalTime(time, localTime)) {
        return "Invalid time";
    }
    std::ostringstream oss;
    oss << std::put_time(&localTime, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

/*
 * Function: formatDate
 * Purpose:  Extracts date portion only from a timestamp.
 * Returns:  String like "2026-06-10" for daily revenue filtering.
 */
std::string formatDate(const std::chrono::system_clock::time_point& tp) {
    std::time_t time = std::chrono::system_clock::to_time_t(tp);
    std::tm localTime{};
    if (!toLocalTime(time, localTime)) {
        return "Invalid date";
    }
    std::ostringstream oss;
    oss << std::put_time(&localTime, "%Y-%m-%d");
    return oss.str();
}

/*
 * Function: isFutureTime
 * Purpose:  Blocks future entry/exit times — only past or present allowed.
 * Returns:  true if the given time is after right now.
 */
bool isFutureTime(const std::chrono::system_clock::time_point& tp) {
    return tp > nowTime();
}

/*
 * Function: calculateBilledHours
 * Purpose:  Calculates billable hours using ceiling (partial hour = full hour).
 * Rules:    15 minutes -> 1 hour, 1 hour 20 minutes -> 2 hours.
 */
int calculateBilledHours(const std::chrono::system_clock::time_point& entry,
                         const std::chrono::system_clock::time_point& exit) {
    long long minutes =
        std::chrono::duration_cast<std::chrono::minutes>(exit - entry).count();
    if (minutes <= 0) {
        return 1;
    }
    return static_cast<int>((minutes + 59) / 60);
}

/*
 * Function: isValidPastOrTodayDate
 * Purpose:  Validates date input for daily revenue report (option 9).
 * Rules:    Format YYYY-MM-DD, valid month/day, not a future date.
 */
bool isValidPastOrTodayDate(const std::string& date, std::string& errorMessage) {
    std::string trimmed = trimString(date);

    if (trimmed.empty()) {
        errorMessage = "Date must not be empty.";
        return false;
    }

    std::tm tm{};
    std::istringstream iss(trimmed);
    iss >> std::get_time(&tm, "%Y-%m-%d");
    if (iss.fail()) {
        errorMessage = "Invalid date format. Use YYYY-MM-DD.";
        return false;
    }

    // Extra validation: month and day must be realistic
    if (tm.tm_mon < 0 || tm.tm_mon > 11) {
        errorMessage = "Invalid month in date. Use YYYY-MM-DD.";
        return false;
    }
    if (tm.tm_mday < 1 || tm.tm_mday > 31) {
        errorMessage = "Invalid day in date. Use YYYY-MM-DD.";
        return false;
    }

    if (trimmed > formatDate(nowTime())) {
        errorMessage = "Future dates are not allowed.";
        return false;
    }

    errorMessage.clear();
    return true;
}

// =============================================================================
// OOP: Printable interface — polymorphism for display objects
// =============================================================================

/*
 * Class: Printable (abstract base class)
 * Purpose: Forces child classes to provide a toString() method.
 * OOP:     Demonstrates abstraction and polymorphism.
 */
class Printable {
public:
    virtual std::string toString() const = 0;
    virtual ~Printable() = default;
};

// =============================================================================
// TASK 1: ParkingSlot class — slot configuration and status
// =============================================================================

/*
 * Class: ParkingSlot
 * Purpose: Represents one physical parking space in the lot.
 * Stores:  Slot ID, supported vehicle type, zone, and availability status.
 * DSA:     Stored inside unordered_map<string, ParkingSlot> for O(1) access.
 */
class ParkingSlot : public Printable {
private:
    std::string slotId;
    VehicleType supportedType;
    std::string zone;
    SlotStatus status;

public:
    /*
     * Constructor: Creates a new parking slot with given attributes.
     * Default status is Available unless specified otherwise.
     */
    ParkingSlot(const std::string& id, VehicleType type, const std::string& zoneName,
                SlotStatus initialStatus = SlotStatus::Available)
        : slotId(id), supportedType(type), zone(zoneName), status(initialStatus) {}

    /* Getter: Returns unique slot identifier */
    const std::string& getSlotId() const { return slotId; }

    /* Getter: Returns which vehicle type this slot supports */
    VehicleType getSupportedType() const { return supportedType; }

    /* Getter: Returns location zone of the slot */
    const std::string& getZone() const { return zone; }

    /* Getter: Returns current Available/Occupied status */
    SlotStatus getStatus() const { return status; }

    /* Setter: Updates slot status when vehicle enters or exits */
    void setStatus(SlotStatus newStatus) { status = newStatus; }

    /* Returns true if slot can accept a new vehicle */
    bool isAvailable() const { return status == SlotStatus::Available; }

    /*
     * Function: toString (override)
     * Purpose:  Formats slot details for console display.
     */
    std::string toString() const override {
        std::ostringstream oss;
        oss << "Slot ID: " << slotId
            << " | Type: " << vehicleTypeToString(supportedType)
            << " | Zone: " << zone
            << " | Status: " << slotStatusToString(status);
        return oss.str();
    }
};

// =============================================================================
// TASK 2: ParkingRecord class — active (currently parked) vehicle
// =============================================================================

/*
 * Class: ParkingRecord
 * Purpose: Tracks a vehicle that is still inside the parking lot.
 * DSA:     Stored in unordered_map<string, ParkingRecord> keyed by plate number.
 */
class ParkingRecord {
private:
    std::string plateNumber;
    VehicleType vehicleType;
    std::string slotId;
    std::chrono::system_clock::time_point entryTime;

public:
    /* Constructor: Saves plate, type, allocated slot, and entry timestamp */
    ParkingRecord(const std::string& plate, VehicleType type, const std::string& slot,
                  std::chrono::system_clock::time_point entry)
        : plateNumber(plate), vehicleType(type), slotId(slot), entryTime(entry) {}

    const std::string& getPlateNumber() const { return plateNumber; }
    VehicleType getVehicleType() const { return vehicleType; }
    const std::string& getSlotId() const { return slotId; }
    std::chrono::system_clock::time_point getEntryTime() const { return entryTime; }
};

// =============================================================================
// TASK 4: ParkingTransaction class — completed parking session
// =============================================================================

/*
 * Class: ParkingTransaction
 * Purpose: Permanent record created when a vehicle exits and pays.
 * DSA:     Stored in vector<ParkingTransaction> for history traversal/reports.
 * Note:    Fee and rate are frozen at exit time — later price changes do not alter this.
 */
class ParkingTransaction : public Printable {
private:
    std::string plateNumber;
    VehicleType vehicleType;
    std::string slotId;
    std::string zone;
    std::chrono::system_clock::time_point entryTime;
    std::chrono::system_clock::time_point exitTime;
    int billedHours;
    double ratePerHour;
    double totalFee;

public:
    /* Constructor: Builds a complete transaction snapshot at vehicle exit */
    ParkingTransaction(const std::string& plate, VehicleType type, const std::string& slot,
                       const std::string& zoneName,
                       std::chrono::system_clock::time_point entry,
                       std::chrono::system_clock::time_point exit,
                       int hours, double rate, double fee)
        : plateNumber(plate), vehicleType(type), slotId(slot), zone(zoneName),
          entryTime(entry), exitTime(exit), billedHours(hours),
          ratePerHour(rate), totalFee(fee) {}

    const std::string& getPlateNumber() const { return plateNumber; }
    std::chrono::system_clock::time_point getExitTime() const { return exitTime; }
    double getTotalFee() const { return totalFee; }

    /*
     * Function: toString (override)
     * Purpose:  Displays full transaction details including fee breakdown.
     */
    std::string toString() const override {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(0);
        oss << "Plate: " << plateNumber
            << " | Type: " << vehicleTypeToString(vehicleType)
            << " | Slot: " << slotId << " (" << zone << ")"
            << " | Entry: " << formatTimePoint(entryTime)
            << " | Exit: " << formatTimePoint(exitTime)
            << " | Billed Hours: " << billedHours
            << " | Rate: " << ratePerHour << " RWF/hr"
            << " | Fee: " << totalFee << " RWF";
        return oss.str();
    }
};

// =============================================================================
// TASK 3: ParkingRateManager class — tariffs and price updates
// =============================================================================

/*
 * Class: ParkingRateManager
 * Purpose: Manages hourly parking prices per vehicle type.
 * DSA:     unordered_map<VehicleType, double> for O(1) lookup and update.
 */
class ParkingRateManager {
private:
    std::unordered_map<VehicleType, double> hourlyRates;

public:
    /*
     * Constructor: Sets default starting tariffs from project specification.
     * Motorcycle: 500 RWF | Car: 1000 RWF | Truck: 1500 RWF (extension default)
     */
    ParkingRateManager() {
        hourlyRates[VehicleType::Motorcycle] = 500.0;
        hourlyRates[VehicleType::Car] = 1000.0;
        hourlyRates[VehicleType::Truck] = 1500.0;
    }

    /*
     * Function: getRate
     * Purpose:  Returns current hourly rate for a vehicle type at exit time.
     */
    double getRate(VehicleType type) const {
        auto it = hourlyRates.find(type);
        return (it != hourlyRates.end()) ? it->second : 0.0;
    }

    /*
     * Function: updateRate
     * Purpose:  Changes hourly price while program is running.
     * Validates: Rate must be positive and not above MAX_HOURLY_RATE.
     * Note:      Does NOT change fees already stored in transaction history.
     */
    bool updateRate(VehicleType type, double newRate, std::string& errorMessage) {
        if (newRate <= 0) {
            errorMessage = "Parking rate must be a positive number.";
            return false;
        }
        if (newRate > MAX_HOURLY_RATE) {
            errorMessage = "Parking rate is too high. Enter a realistic value.";
            return false;
        }
        hourlyRates[type] = newRate;
        errorMessage.clear();
        return true;
    }

    /*
     * Function: displayRates
     * Purpose:  Prints all current hourly tariffs to the console.
     */
    void displayRates() const {
        std::cout << "\n--- Current Parking Rates (RWF per hour) ---\n";
        for (const auto& pair : hourlyRates) {
            std::cout << "  " << vehicleTypeToString(pair.first) << ": "
                      << std::fixed << std::setprecision(0) << pair.second << " RWF\n";
        }
    }
};

// =============================================================================
// CORE SYSTEM: SmartParkingSystem — main controller for all 5 tasks
// =============================================================================

/*
 * Class: SmartParkingSystem
 * Purpose: Central class that connects slots, vehicles, rates, and reports.
 * OOP:     Acts as a facade — menu calls this class, not internal maps directly.
 */
class SmartParkingSystem {
private:
    std::unordered_map<std::string, ParkingSlot> slots;              // Task 1
    std::unordered_map<std::string, ParkingRecord> activeVehicles;   // Task 2
    std::vector<ParkingTransaction> transactionHistory;              // Task 4
    std::unordered_map<VehicleType, std::vector<std::string>> availableByType;
    ParkingRateManager rateManager;                                  // Task 3

    /*
     * Function: isNonEmpty (private helper)
     * Purpose:  Checks that a string is not blank or whitespace-only.
     */
    static bool isNonEmpty(const std::string& value) {
        for (char ch : value) {
            if (!std::isspace(static_cast<unsigned char>(ch))) {
                return true;
            }
        }
        return false;
    }

    /*
     * Function: addToAvailableIndex (private helper)
     * Purpose:  Adds a free slot ID to the quick-lookup list for its vehicle type.
     * DSA op:   Insertion into vector inside unordered_map.
     */
    void addToAvailableIndex(const ParkingSlot& slot) {
        if (slot.isAvailable()) {
            availableByType[slot.getSupportedType()].push_back(slot.getSlotId());
        }
    }

    /*
     * Function: removeFromAvailableIndex (private helper)
     * Purpose:  Removes slot ID from available list when it becomes occupied.
     * DSA op:   Deletion from vector using erase-remove idiom.
     */
    void removeFromAvailableIndex(const std::string& slotId, VehicleType type) {
        auto& bucket = availableByType[type];
        bucket.erase(std::remove(bucket.begin(), bucket.end(), slotId), bucket.end());
    }

    /*
     * Function: findAvailableSlot (private helper)
     * Purpose:  Finds the first free slot matching the requested vehicle type.
     * Returns:  Slot ID string, or empty string if none available.
     */
    std::string findAvailableSlot(VehicleType vehicleType) const {
        auto it = availableByType.find(vehicleType);
        if (it == availableByType.end() || it->second.empty()) {
            return "";
        }
        return it->second.front();
    }

    /*
     * Function: hasSlotTypeConfigured (private helper)
     * Purpose:  Checks whether any slot exists for a given vehicle type.
     * Used to:  Give clearer error when lot has no Car slots but user enters a Car.
     */
    bool hasSlotTypeConfigured(VehicleType vehicleType) const {
        for (const auto& pair : slots) {
            if (pair.second.getSupportedType() == vehicleType) {
                return true;
            }
        }
        return false;
    }

public:
    /*
     * Function: configureSlot (Task 1)
     * Purpose:  Creates a new parking slot with unique ID, type, zone, and status.
     * Validates: Slot ID format, zone format, duplicate ID rejection.
     * DSA op:    Insertion into unordered_map.
     */
    bool configureSlot(const std::string& slotId, VehicleType type,
                       const std::string& zone, std::string& errorMessage) {
        std::string cleanId, cleanZone;

        if (!isValidSlotId(slotId, cleanId, errorMessage)) {
            return false;
        }
        if (!isValidZone(zone, cleanZone, errorMessage)) {
            return false;
        }
        if (slots.count(cleanId) > 0) {
            errorMessage = "Duplicate slot ID. Each slot must be uniquely identified.";
            return false;
        }

        ParkingSlot slot(cleanId, type, cleanZone, SlotStatus::Available);
        slots.emplace(cleanId, slot);
        addToAvailableIndex(slot);
        errorMessage.clear();
        return true;
    }

    /*
     * Function: registerEntry (Task 2)
     * Purpose:  Registers vehicle entry using the current system time.
     * Calls:    registerEntryAt with nowTime().
     */
    bool registerEntry(const std::string& plateNumber, VehicleType vehicleType,
                       std::string& allocatedSlot, std::string& errorMessage) {
        return registerEntryAt(plateNumber, vehicleType, nowTime(),
                               allocatedSlot, errorMessage);
    }

    /*
     * Function: registerEntryAt (Task 2 — with custom time for demo)
     * Purpose:  Registers entry, allocates matching slot, marks slot Occupied.
     * Validates: Plate format, no duplicate active plate, no future time,
     *            slots must exist, suitable slot must be available.
     */
    bool registerEntryAt(const std::string& plateNumber, VehicleType vehicleType,
                         const std::chrono::system_clock::time_point& entryTime,
                         std::string& allocatedSlot, std::string& errorMessage) {
        std::string plate;
        if (!isValidPlateFormat(plateNumber, plate, errorMessage)) {
            return false;
        }
        if (slots.empty()) {
            errorMessage = "No parking slots configured. Please add slots first (Option 1).";
            return false;
        }
        if (activeVehicles.count(plate) > 0) {
            errorMessage = "Vehicle '" + plate + "' is already parked. Exit first before re-entry.";
            return false;
        }
        if (isFutureTime(entryTime)) {
            errorMessage = "Future entry time is not allowed.";
            return false;
        }
        if (!hasSlotTypeConfigured(vehicleType)) {
            errorMessage = "No slots configured for " + vehicleTypeToString(vehicleType) + ".";
            return false;
        }

        allocatedSlot = findAvailableSlot(vehicleType);
        if (allocatedSlot.empty()) {
            errorMessage = "No suitable parking slot available for "
                           + vehicleTypeToString(vehicleType) + ".";
            return false;
        }

        auto slotIt = slots.find(allocatedSlot);
        if (slotIt == slots.end() || !slotIt->second.isAvailable()) {
            errorMessage = "Selected slot is no longer available. Please try again.";
            return false;
        }

        slotIt->second.setStatus(SlotStatus::Occupied);
        removeFromAvailableIndex(allocatedSlot, vehicleType);
        activeVehicles.emplace(plate,
            ParkingRecord(plate, vehicleType, allocatedSlot, entryTime));

        errorMessage.clear();
        return true;
    }

    /*
     * Function: registerExit (Task 4)
     * Purpose:  Processes vehicle exit at current time, calculates fee (Task 3).
     */
    bool registerExit(const std::string& plateNumber, ParkingTransaction& transaction,
                      std::string& errorMessage) {
        return registerExitAt(plateNumber, nowTime(), transaction, errorMessage);
    }

    /*
     * Function: registerExitAt (Task 4 — with custom exit time for demo)
     * Purpose:  Releases slot, calculates billed hours and fee, saves transaction.
     * Validates: Plate format, vehicle must be parked, no future exit,
     *            exit not before entry, valid parking rate exists.
     * DSA ops:   Delete from activeVehicles map, insert into history vector,
     *            update slot status in slots map.
     */
    bool registerExitAt(const std::string& plateNumber,
                        const std::chrono::system_clock::time_point& exitTime,
                        ParkingTransaction& transaction, std::string& errorMessage) {
        std::string plate;
        if (!isValidPlateFormat(plateNumber, plate, errorMessage)) {
            return false;
        }

        auto vehicleIt = activeVehicles.find(plate);
        if (vehicleIt == activeVehicles.end()) {
            errorMessage = "Vehicle '" + plate + "' is not currently parked. Cannot process exit.";
            return false;
        }

        if (isFutureTime(exitTime)) {
            errorMessage = "Future exit time is not allowed.";
            return false;
        }

        const ParkingRecord& record = vehicleIt->second;
        if (exitTime < record.getEntryTime()) {
            errorMessage = "Exit time cannot be earlier than entry time.";
            return false;
        }

        auto slotIt = slots.find(record.getSlotId());
        if (slotIt == slots.end()) {
            errorMessage = "Allocated slot not found. Please contact administrator.";
            return false;
        }

        double rate = rateManager.getRate(record.getVehicleType());
        if (rate <= 0) {
            errorMessage = "No valid parking rate found for this vehicle type.";
            return false;
        }

        int billedHours = calculateBilledHours(record.getEntryTime(), exitTime);
        double totalFee = billedHours * rate;

        transaction = ParkingTransaction(
            record.getPlateNumber(), record.getVehicleType(), record.getSlotId(),
            slotIt->second.getZone(), record.getEntryTime(), exitTime,
            billedHours, rate, totalFee);

        transactionHistory.push_back(transaction);

        slotIt->second.setStatus(SlotStatus::Available);
        addToAvailableIndex(slotIt->second);
        activeVehicles.erase(vehicleIt);

        errorMessage.clear();
        return true;
    }

    /*
     * Function: updateParkingRate (Task 3)
     * Purpose:  Wrapper that delegates rate update to ParkingRateManager.
     */
    bool updateParkingRate(VehicleType type, double newRate, std::string& errorMessage) {
        return rateManager.updateRate(type, newRate, errorMessage);
    }

    /*
     * Function: displayAllSlots
     * Purpose:  Report — lists every configured slot and its status.
     * DSA op:   Traversal of unordered_map.
     */
    void displayAllSlots() const {
        std::cout << "\n--- All Parking Slots ---\n";
        if (slots.empty()) {
            std::cout << "  No slots configured.\n";
            return;
        }
        for (const auto& pair : slots) {
            std::cout << "  " << pair.second.toString() << "\n";
        }
    }

    /*
     * Function: displayAvailableSlots
     * Purpose:  Report — shows only slots that are currently free.
     */
    void displayAvailableSlots() const {
        std::cout << "\n--- Available Parking Slots ---\n";
        bool found = false;
        for (const auto& pair : slots) {
            if (pair.second.isAvailable()) {
                std::cout << "  " << pair.second.toString() << "\n";
                found = true;
            }
        }
        if (!found) {
            std::cout << "  No available slots.\n";
        }
    }

    /*
     * Function: displayParkedVehicles
     * Purpose:  Report — lists all vehicles currently inside the parking lot.
     * DSA op:   Traversal of activeVehicles unordered_map.
     */
    void displayParkedVehicles() const {
        std::cout << "\n--- Currently Parked Vehicles ---\n";
        if (activeVehicles.empty()) {
            std::cout << "  No vehicles parked.\n";
            return;
        }
        for (const auto& pair : activeVehicles) {
            const ParkingRecord& r = pair.second;
            std::cout << "  Plate: " << r.getPlateNumber()
                      << " | Type: " << vehicleTypeToString(r.getVehicleType())
                      << " | Slot: " << r.getSlotId()
                      << " | Entry: " << formatTimePoint(r.getEntryTime()) << "\n";
        }
    }

    /*
     * Function: displayTransactionHistory
     * Purpose:  Report — shows all completed exit transactions.
     * DSA op:   Traversal of transactionHistory vector.
     */
    void displayTransactionHistory() const {
        std::cout << "\n--- Completed Parking Transactions ---\n";
        if (transactionHistory.empty()) {
            std::cout << "  No completed transactions.\n";
            return;
        }
        for (const auto& tx : transactionHistory) {
            std::cout << "  " << tx.toString() << "\n";
        }
    }

    /*
     * Function: displayVehicleHistory
     * Purpose:  Report — filters transaction history for one plate number.
     * Validates: Plate format before searching.
     */
    void displayVehicleHistory(const std::string& plateNumber, std::string& errorMessage) const {
        std::string plate;
        if (!isValidPlateFormat(plateNumber, plate, errorMessage)) {
            return;
        }
        std::cout << "\n--- History for Plate: " << plate << " ---\n";
        bool found = false;
        for (const auto& tx : transactionHistory) {
            if (tx.getPlateNumber() == plate) {
                std::cout << "  " << tx.toString() << "\n";
                found = true;
            }
        }
        if (!found) {
            std::cout << "  No records found.\n";
        }
    }

    /*
     * Function: displayDailyRevenue
     * Purpose:  Report — sums all fees for transactions that exited on a given date.
     */
    void displayDailyRevenue(const std::string& date) const {
        std::cout << "\n--- Daily Revenue (" << date << ") ---\n";
        double total = 0.0;
        int count = 0;
        for (const auto& tx : transactionHistory) {
            if (formatDate(tx.getExitTime()) == date) {
                std::cout << "  " << tx.getPlateNumber()
                          << " | Fee: " << tx.getTotalFee() << " RWF\n";
                total += tx.getTotalFee();
                ++count;
            }
        }
        std::cout << "  Transactions: " << count << "\n";
        std::cout << "  Total Revenue: " << total << " RWF\n";
    }

    /*
     * Function: displayCurrentRates
     * Purpose:  Shows active hourly tariffs for all vehicle types.
     */
    void displayCurrentRates() const {
        rateManager.displayRates();
    }

    /*
     * Function: loadDemoSlots
     * Purpose:  Quickly inserts sample slots for testing and demonstration.
     */
    void loadDemoSlots() {
        std::string err;
        configureSlot("M-01", VehicleType::Motorcycle, "Zone A", err);
        configureSlot("M-02", VehicleType::Motorcycle, "Zone A", err);
        configureSlot("C-01", VehicleType::Car, "Zone B", err);
        configureSlot("C-02", VehicleType::Car, "Zone B", err);
        configureSlot("C-03", VehicleType::Car, "Zone C", err);
        configureSlot("T-01", VehicleType::Truck, "Zone D", err);
    }
};

// =============================================================================
// INPUT HELPERS — safe console reading with bounded retries
// =============================================================================

/*
 * Function: clearInputStream
 * Purpose:  Clears failed cin state and discards leftover characters on the line.
 * Used after: Invalid numeric input to prevent program crash.
 */
void clearInputStream() {
    std::cin.clear();
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
}

/*
 * Function: readIntInRange
 * Purpose:  Reads a whole number menu choice within a valid range.
 * Validates: Must be integer, not letter/symbol, within min-max range.
 * Retries:   Up to MAX_INPUT_ATTEMPTS, then returns false.
 */
bool readIntInRange(int& value, int minVal, int maxVal, const std::string& prompt) {
    for (int attempt = 1; attempt <= MAX_INPUT_ATTEMPTS; ++attempt) {
        std::cout << prompt;
        if (std::cin >> value) {
            clearInputStream();
            if (value >= minVal && value <= maxVal) {
                return true;
            }
            std::cout << "Invalid input! Please enter a valid choice ("
                      << minVal << "-" << maxVal << ").\n";
        } else {
            clearInputStream();
            std::cout << "Invalid input! Please enter a valid number.\n";
        }
    }
    std::cout << "Too many invalid attempts. Returning to main menu.\n";
    return false;
}

/*
 * Function: readPositiveDouble
 * Purpose:  Reads a parking rate value from the user.
 * Validates: Must be numeric and greater than zero.
 */
bool readPositiveDouble(double& value, const std::string& prompt) {
    for (int attempt = 1; attempt <= MAX_INPUT_ATTEMPTS; ++attempt) {
        std::cout << prompt;
        if (std::cin >> value) {
            clearInputStream();
            if (value > 0) {
                return true;
            }
            std::cout << "Invalid input! Rate must be a positive number.\n";
        } else {
            clearInputStream();
            std::cout << "Invalid input! Please enter a valid number.\n";
        }
    }
    std::cout << "Too many invalid attempts. Returning to main menu.\n";
    return false;
}

/*
 * Function: readNonEmptyLine
 * Purpose:  Reads one line of text that cannot be blank.
 * Used for: Slot ID, zone, and other required text fields.
 */
bool readNonEmptyLine(std::string& value, const std::string& prompt) {
    for (int attempt = 1; attempt <= MAX_INPUT_ATTEMPTS; ++attempt) {
        std::cout << prompt;
        std::getline(std::cin, value);

        if (!trimString(value).empty()) {
            value = trimString(value);
            return true;
        }
        std::cout << "Invalid input! Value must not be empty.\n";
    }
    std::cout << "Too many invalid attempts. Returning to main menu.\n";
    return false;
}

/*
 * Function: readValidSlotId
 * Purpose:  Reads and validates slot ID format from the user.
 */
bool readValidSlotId(std::string& slotId, const std::string& prompt) {
    std::string input, error;
    for (int attempt = 1; attempt <= MAX_INPUT_ATTEMPTS; ++attempt) {
        std::cout << prompt;
        std::getline(std::cin, input);
        if (isValidSlotId(input, slotId, error)) {
            return true;
        }
        std::cout << "Invalid slot ID: " << error << "\n";
    }
    std::cout << "Too many invalid attempts. Returning to main menu.\n";
    return false;
}

/*
 * Function: readValidZone
 * Purpose:  Reads and validates zone name from the user.
 */
bool readValidZone(std::string& zone, const std::string& prompt) {
    std::string input, error;
    for (int attempt = 1; attempt <= MAX_INPUT_ATTEMPTS; ++attempt) {
        std::cout << prompt;
        std::getline(std::cin, input);
        if (isValidZone(input, zone, error)) {
            return true;
        }
        std::cout << "Invalid zone: " << error << "\n";
    }
    std::cout << "Too many invalid attempts. Returning to main menu.\n";
    return false;
}

/*
 * Function: readVehicleType
 * Purpose:  Reads vehicle type as text (Car/Truck/Motorcycle).
 * Validates: Case-insensitive — car, CAR, and Car are all accepted.
 */
bool readVehicleType(VehicleType& type) {
    std::string input;
    for (int attempt = 1; attempt <= MAX_INPUT_ATTEMPTS; ++attempt) {
        std::cout << "Vehicle Type (Car/Truck/Motorcycle): ";
        std::getline(std::cin, input);
        input = trimString(input);

        if (input.empty()) {
            std::cout << "Invalid input! Value must not be empty.\n";
            continue;
        }
        if (parseVehicleTypeFromText(input, type)) {
            return true;
        }
        std::cout << "Invalid vehicle type! Enter Car, Truck, or Motorcycle.\n";
    }
    std::cout << "Too many invalid attempts. Returning to main menu.\n";
    return false;
}

/*
 * Function: readValidPlate
 * Purpose:  Reads and validates plate number format from the user.
 */
bool readValidPlate(std::string& plate, const std::string& prompt) {
    std::string input, error;
    for (int attempt = 1; attempt <= MAX_INPUT_ATTEMPTS; ++attempt) {
        std::cout << prompt;
        std::getline(std::cin, input);

        if (trimString(input).empty()) {
            std::cout << "Invalid input! Plate number must not be empty.\n";
            continue;
        }
        if (isValidPlateFormat(input, plate, error)) {
            return true;
        }
        std::cout << "Invalid plate: " << error << "\n";
    }
    std::cout << "Too many invalid attempts. Returning to main menu.\n";
    return false;
}

// =============================================================================
// MENU HANDLERS — connect user choices to system operations
// =============================================================================

/*
 * Function: printMainMenu
 * Purpose:  Displays all available operations to the user.
 */
void printMainMenu() {
    std::cout << "\n========================================\n";
    std::cout << "  KIGALI SMART PARKING MANAGEMENT SYSTEM\n";
    std::cout << "========================================\n";
    std::cout << "  1.  Configure parking slot\n";
    std::cout << "  2.  View all parking slots\n";
    std::cout << "  3.  View available slots\n";
    std::cout << "  4.  Register vehicle entry\n";
    std::cout << "  5.  Register vehicle exit\n";
    std::cout << "  6.  View parked vehicles\n";
    std::cout << "  7.  View transaction history\n";
    std::cout << "  8.  View vehicle history by plate\n";
    std::cout << "  9.  View daily revenue report\n";
    std::cout << "  10. View current parking rates\n";
    std::cout << "  11. Update parking rate\n";
    std::cout << "  12. Load demo parking slots\n";
    std::cout << "  13. Run automated test demonstration\n";
    std::cout << "  0.  Exit\n";
    std::cout << "----------------------------------------\n";
}

/*
 * Function: handleConfigureSlot
 * Purpose:  Menu option 1 — guides user through slot configuration (Task 1).
 */
void handleConfigureSlot(SmartParkingSystem& system) {
    std::string slotId, zone;
    VehicleType type;

    if (!readValidSlotId(slotId, "Enter Slot ID: ")) return;
    if (!readVehicleType(type)) return;
    if (!readValidZone(zone, "Enter zone (e.g., Zone A): ")) return;

    std::string error;
    if (system.configureSlot(slotId, type, zone, error)) {
        std::cout << "Slot configured successfully.\n";
    } else {
        std::cout << "Error: " << error << "\n";
    }
}

/*
 * Function: handleRegisterEntry
 * Purpose:  Menu option 4 — registers a new vehicle entry (Task 2).
 */
void handleRegisterEntry(SmartParkingSystem& system) {
    std::string plate;
    VehicleType type;

    if (!readValidPlate(plate, "Enter vehicle plate number (e.g., RAB123A): ")) return;
    if (!readVehicleType(type)) return;

    std::string slot, error;
    if (system.registerEntry(plate, type, slot, error)) {
        std::cout << "Entry registered. Allocated slot: " << slot << "\n";
        std::cout << "Entry time: " << formatTimePoint(nowTime()) << "\n";
    } else {
        std::cout << "Entry failed: " << error << "\n";
    }
}

/*
 * Function: handleRegisterExit
 * Purpose:  Menu option 5 — processes exit, fee, and history update (Task 4).
 */
void handleRegisterExit(SmartParkingSystem& system) {
    std::string plate;
    if (!readValidPlate(plate, "Enter vehicle plate number (e.g., RAB123A): ")) return;

    ParkingTransaction tx("", VehicleType::Car, "", "",
                          nowTime(), nowTime(), 0, 0, 0);
    std::string error;

    try {
        if (system.registerExit(plate, tx, error)) {
            std::cout << "\nExit processed successfully.\n";
            std::cout << tx.toString() << "\n";
        } else {
            std::cout << "Exit failed: " << error << "\n";
        }
    } catch (const std::exception& ex) {
        std::cout << "Unexpected error during exit: " << ex.what() << "\n";
    }
}

/*
 * Function: handleUpdateRate
 * Purpose:  Menu option 11 — updates hourly parking price (Task 3).
 */
void handleUpdateRate(SmartParkingSystem& system) {
    VehicleType type;
    double newRate = 0;

    if (!readVehicleType(type)) return;
    if (!readPositiveDouble(newRate, "Enter new hourly rate (RWF): ")) return;

    std::string error;
    if (system.updateParkingRate(type, newRate, error)) {
        std::cout << "Rate updated for " << vehicleTypeToString(type) << ".\n";
        std::cout << "Completed transactions are not affected.\n";
    } else {
        std::cout << "Update failed: " << error << "\n";
    }
}

/*
 * Function: runAutomatedDemo
 * Purpose:  Menu option 13 — runs built-in tests to demonstrate all features.
 * Tests:    Billing rules, duplicate entry, truck parking, rate update,
 *           future date rejection, and reports.
 */
void runAutomatedDemo(SmartParkingSystem& system) {
    std::cout << "\n=== AUTOMATED TEST DEMONSTRATION ===\n";

    system.loadDemoSlots();
    std::cout << "Demo slots loaded (6 slots).\n";

    auto now = nowTime();
    std::string slot, error;
    ParkingTransaction tx("", VehicleType::Car, "", "", now, now, 0, 0, 0);

    auto entry1 = now - std::chrono::minutes(15);
    if (system.registerEntryAt("RAD101M", VehicleType::Motorcycle, entry1, slot, error)) {
        std::cout << "Test 1: Motorcycle entered slot " << slot << " (15 min ago).\n";
        system.registerExitAt("RAD101M", now, tx, error);
        std::cout << "  Exit: " << tx.toString() << "\n";
    } else {
        std::cout << "Test 1 failed: " << error << "\n";
    }

    auto entry2 = now - std::chrono::minutes(80);
    if (system.registerEntryAt("RAD202C", VehicleType::Car, entry2, slot, error)) {
        std::cout << "Test 2: Car entered slot " << slot << " (1h20 ago).\n";
        system.registerExitAt("RAD202C", now, tx, error);
        std::cout << "  Exit: " << tx.toString() << "\n";
    }

    if (system.registerEntry("RAD505C", VehicleType::Car, slot, error)) {
        std::cout << "Test 3: Car RAD505C parked in slot " << slot << ".\n";
        if (!system.registerEntry("RAD505C", VehicleType::Car, slot, error)) {
            std::cout << "Test 3: Duplicate entry rejected -> " << error << "\n";
        }
        system.registerExit("RAD505C", tx, error);
    }

    auto entry4 = now - std::chrono::minutes(45);
    if (system.registerEntryAt("RAD303T", VehicleType::Truck, entry4, slot, error)) {
        std::cout << "Test 4: Truck entered slot " << slot << ".\n";
        system.registerExitAt("RAD303T", now, tx, error);
        std::cout << "  Exit: " << tx.toString() << "\n";
    }

    system.updateParkingRate(VehicleType::Car, 1200.0, error);
    std::cout << "Test 5: Car rate updated to 1200 RWF/hr.\n";

    auto entry5 = now - std::chrono::minutes(30);
    if (system.registerEntryAt("RAD404C", VehicleType::Car, entry5, slot, error)) {
        system.registerExitAt("RAD404C", now, tx, error);
        std::cout << "Test 5 exit: " << tx.toString() << "\n";
    }

    auto futureTime = now + std::chrono::hours(2);
    if (!system.registerEntryAt("RAD999X", VehicleType::Car, futureTime, slot, error)) {
        std::cout << "Test 6: Future entry rejected -> " << error << "\n";
    }

    system.displayDailyRevenue(formatDate(now));
    system.displayAvailableSlots();
    std::cout << "=== DEMONSTRATION COMPLETE ===\n";
}

// =============================================================================
// MAIN — program entry point; runs menu until user chooses Exit (0)
// =============================================================================

/*
 * Function: main
 * Purpose:  Starts the system, shows menu, handles user choices in a loop.
 * Stability: try-catch blocks ensure invalid input never crashes the program.
 */
int main() {
    SmartParkingSystem system;

    std::cout << "Kigali Smart Parking Management System\n";
    std::cout << "In-memory storage: all data is kept in RAM only while the program runs.\n";
    std::cout << "Default rates: Motorcycle 500 | Car 1000 | Truck 1500 RWF/hr\n";

    bool running = true;
    while (running) {
        try {
            printMainMenu();

            int choice = 0;
            if (!readIntInRange(choice, 0, 13, "Enter Choice: ")) {
                continue;
            }

            switch (choice) {
                case 1:
                    handleConfigureSlot(system);
                    break;
                case 2:
                    system.displayAllSlots();
                    break;
                case 3:
                    system.displayAvailableSlots();
                    break;
                case 4:
                    handleRegisterEntry(system);
                    break;
                case 5:
                    handleRegisterExit(system);
                    break;
                case 6:
                    system.displayParkedVehicles();
                    break;
                case 7:
                    system.displayTransactionHistory();
                    break;
                case 8: {
                    std::string plate, historyError;
                    if (readValidPlate(plate, "Enter plate number (e.g., RAB123A): ")) {
                        system.displayVehicleHistory(plate, historyError);
                        if (!historyError.empty()) {
                            std::cout << historyError << "\n";
                        }
                    }
                    break;
                }
                case 9: {
                    std::string date;
                    std::cout << "Enter date (YYYY-MM-DD) or press Enter for today: ";
                    std::getline(std::cin, date);
                    date = trimString(date);
                    if (date.empty()) {
                        date = formatDate(nowTime());
                    }
                    std::string dateError;
                    if (isValidPastOrTodayDate(date, dateError)) {
                        system.displayDailyRevenue(date);
                    } else {
                        std::cout << dateError << "\n";
                    }
                    break;
                }
                case 10:
                    system.displayCurrentRates();
                    break;
                case 11:
                    handleUpdateRate(system);
                    break;
                case 12:
                    system.loadDemoSlots();
                    std::cout << "Demo slots loaded.\n";
                    break;
                case 13:
                    runAutomatedDemo(system);
                    break;
                case 0:
                    running = false;
                    std::cout << "Exiting. Goodbye!\n";
                    break;
                default:
                    std::cout << "Invalid input! Please enter a valid choice (0-13).\n";
                    break;
            }
        } catch (const std::exception& ex) {
            std::cout << "System error: " << ex.what() << "\n";
            std::cout << "Program continues running.\n";
        } catch (...) {
            std::cout << "Unknown error occurred. Program continues running.\n";
        }
    }

    return 0;
}
