#pragma once
#include <array>
#include <cstdint>

// Temp
#define REFACTORED_CODE_BUILD 1

// Messages to the IC can be send/requested by either direct COMMANDs or SUBCOMMANDs
/**
 * @brief The two types of messages
 */
enum class Action : uint16_t
{
    COMMAND, 
    SUBCOMMAND
};
/**
 * @brief An address will consist of the type of message + it's identifier which is either a byte (COMMAND) or two (SUBCOMMAND)
 */
struct Address
{
    Action action;
    uint16_t code;
};

inline constexpr uint32_t RETRIES          = 20;

// Initialization requirements
union ControlStatus
{
    static constexpr Address CONTROL_STATUS = { Action::COMMAND, 0x00 };
    struct __attribute__((packed))
    {
        uint16_t RSVD2 : 8;
        uint16_t LD_ON : 1;
        uint16_t LD_TIMEOUT : 1;
        uint16_t DEEPSLEEP : 1;
        uint16_t RSVD1 : 5;
    } bits;
    uint16_t raw_value;
    static_assert(sizeof(bits) == sizeof(raw_value));
};
union BatteryStatus
{
    static constexpr Address BATTERY_STATUS = { Action::COMMAND, 0x12 };
    struct __attribute__((packed))
    {
        uint16_t CFGUPDATE : 1;
        uint16_t PCHG_MODE : 1;
        uint16_t SLEEP_EN : 1;
        uint16_t POR : 1;
        uint16_t WD : 1;
        uint16_t COW_CHECK : 1;
        uint16_t OTPW : 1;
        uint16_t OTPB : 1;
        uint16_t SEC0 : 1;
        uint16_t SEC1 : 1;
        uint16_t SS : 1;
        uint16_t FUSE : 1;
        uint16_t PF : 1;
        uint16_t SDM : 1;
        uint16_t RSVD : 1;
        uint16_t SLEEP : 1;
    } bits;
    uint16_t raw_value;
    static_assert(sizeof(bits) == sizeof(raw_value));
};

// Protections Firing
union SafetyStatusA
{
    static inline constexpr Address ADDR = { Action::COMMAND, 0x03 };
    struct __attribute__((packed))
    {
        uint8_t RSVD : 2; // Reserved
        uint8_t CUV : 1; // Cell undervoltage
        uint8_t COV : 1; // Cell overvoltage
        uint8_t OCC : 1; // Overcurrent in charge
        uint8_t OCD1 : 1; // Overcurrent in discharge 1
        uint8_t OCD2 : 1; // Overcurrent in discharge 2
        uint8_t SCD : 1; // Short circuit in discharge
    } bits;    // Debounced alerts
    uint8_t raw_status;
    static_assert(sizeof(bits) == sizeof(raw_status));
};
union SafetyStatusB
{
    static inline constexpr Address ADDR = { Action::COMMAND, 0x05 };
    struct __attribute__((packed))
    {
        uint8_t UTC : 1; // Undertemperature in Charge
        uint8_t UTD : 1; // Undertemperature in Discharge
        uint8_t UTINT : 1; // Internal Die Undertemperature
        uint8_t RSVD : 1; // Reserved
        uint8_t OTC : 1; // Overtemperature in Charge
        uint8_t OTD : 1; // Overtemperature in Discharge
        uint8_t OTINT : 1; // Internal Die Overtemperature
        uint8_t OTF : 1; // FET Overtemperature
    } bits;
    uint8_t raw_status;
    static_assert(sizeof(bits) == sizeof(raw_status));
};

// Balancing cell bitmask
enum class CellBalance_BitMask : uint16_t
{
    CELL1 = 0x0001, // 0001
    CELL2 = 0x0002, // 0010
    CELL3 = 0x0008, // 1000
    CELL4 = 0x0010, // 00010000
};

union AlertStatus
{
    static constexpr Address ADDR = { Action::COMMAND, 0x62 };
    struct __attribute__((packed))
    {
        uint16_t WAKE : 1;
        uint16_t ADSCAN : 1;
        uint16_t CB : 1;
        uint16_t FUSE : 1;
        uint16_t SHUTV : 1;
        uint16_t XDSG : 1;
        uint16_t XCHG : 1;
        uint16_t FULLSCAN : 1;

        uint16_t RSVD : 1;
        uint16_t INITCOMP : 1;
        uint16_t INITSTART : 1;
        uint16_t MSK_PFALERT : 1;
        uint16_t MSK_SFALERT : 1; // This bit is set when a safety alert is triggered
        uint16_t PF : 1;
        uint16_t SSA : 1;  // This bit is set when a bit is set in Safety Status A().
        uint16_t SSBC : 1; // This bit is set when a bit is set in Safety Status B() or Safety Status C().
    } bits;
    uint16_t raw_value;
    static_assert(sizeof(bits) == sizeof(raw_value));
};

#if defined(REFACTORED_CODE_BUILD) && REFACTORED_CODE_BUILD
// Important for communication in regards to subcommands
namespace Communications
{
inline constexpr uint16_t REG_LOWER      = 0x3E;
inline constexpr uint16_t REG_UPPER      = 0x3F;
inline constexpr uint16_t REG_DATA       = 0x40;
inline constexpr uint16_t REG_CHECKSUM   = 0x60;
inline constexpr uint16_t REG_DATALENGTH = 0x61;
inline constexpr uint8_t  SUBCOMMAND_BYTES = 4;
} // namespace Communications

// Voltage Readings
struct cellReading : Address
{
};
inline constexpr cellReading CELL1_V = { { Action::COMMAND, 0x14 } };
inline constexpr cellReading CELL2_V = { { Action::COMMAND, 0x16 } };
inline constexpr cellReading CELL3_V = { { Action::COMMAND, 0x1A } };
inline constexpr cellReading CELL4_V = { { Action::COMMAND, 0x1C } };

struct systemReading : Address
{
};
inline constexpr systemReading PACK_V = { { Action::COMMAND, 0x36 } };
inline constexpr systemReading LOAD_V = { { Action::COMMAND, 0x38 } };

inline constexpr Address CURRENT_A = { Action::COMMAND, 0x3A };
inline constexpr Address DIE_TEMPERATURE_C = { Action::COMMAND, 0x68 };

inline constexpr Address EXIT_DEEPSLEEP = { Action::SUBCOMMAND, 0x000E };
inline constexpr Address EXIT_SLEEP = { Action::SUBCOMMAND, 0x009A };
inline constexpr Address CONFIG_UPDATE = { Action::SUBCOMMAND, 0x0090 };
inline constexpr Address CONFIG_EXIT = { Action::SUBCOMMAND, 0x0092 };

inline constexpr Address RESET_PASSQ = { Action::SUBCOMMAND, 0x0082 }; // Resets the accumulated charge and timer

// Internal Configurations
inline constexpr Address MODE_VCELL = { Action::SUBCOMMAND, 0x9304 };

// Protection Configurations [Section 13.3]
inline constexpr Address ALERT_PIN_CONFIG      = { Action::SUBCOMMAND, 0x92FC };
inline constexpr Address MFG_STATUS_CONFIG     = { Action::SUBCOMMAND, 0x9343 };
inline constexpr Address ENABLED_PROTECTIONS_A = { Action::SUBCOMMAND, 0x9261 };
inline constexpr Address PF_ALERT_MASK_A       = { Action::SUBCOMMAND, 0x92C4 };
inline constexpr Address PF_ALERT_MASK_B       = { Action::SUBCOMMAND, 0x92C5 };
inline constexpr Address SF_ALERT_MASK_A       = { Action::SUBCOMMAND, 0x926F };
inline constexpr Address SF_ALERT_MASK_B       = { Action::SUBCOMMAND, 0x9270 };
inline constexpr Address COV_THRESHOLD         = { Action::SUBCOMMAND, 0x9278 };
inline constexpr Address CUV_THRESHOLD         = { Action::SUBCOMMAND, 0x9275 };
inline constexpr Address DEFAULT_ALARM_MASK    = { Action::SUBCOMMAND, 0x926D };

// FET Configurations [Sections 13.3.3, 13.3.6]
inline constexpr Address CHG_PUMP_CONTROL     = { Action::SUBCOMMAND, 0x9309 };
inline constexpr Address CHG_FET_PROTECTIONS_A = { Action::SUBCOMMAND, 0x9265 };
inline constexpr Address CHG_FET_PROTECTIONS_B = { Action::SUBCOMMAND, 0x9266 };
inline constexpr Address CHG_FET_PROTECTIONS_C = { Action::SUBCOMMAND, 0x9267 };
inline constexpr Address DSG_FET_PROTECTIONS_A = { Action::SUBCOMMAND, 0x9269 };
inline constexpr Address DSG_FET_PROTECTIONS_B = { Action::SUBCOMMAND, 0x926A };
inline constexpr Address DSG_FET_PROTECTIONS_C = { Action::SUBCOMMAND, 0x926B };

// Additional Measurements [Section 4]
inline constexpr Address MEASUREMENTS_A = { Action::SUBCOMMAND, 0x0075 };
inline constexpr Address MEASUREMENTS_B = { Action::SUBCOMMAND, 0x0076 };

// Host-controlled cell balancing [Section 10.1], bitmask of cells (see CellBalance_BitMask), 0 turns it off
inline constexpr Address CB_ACTIVE_CELLS = { Action::SUBCOMMAND, 0x0083 };

// Cell voltages captured when a COV/CUV fault fires
struct snapshotReading : Address
{
};
inline constexpr snapshotReading OV_SNAPSHOT = { { Action::SUBCOMMAND, 0x0081 } };
inline constexpr snapshotReading UV_SNAPSHOT = { { Action::SUBCOMMAND, 0x0080 } };

// Calibration
inline constexpr Address CC_GAIN           = { Action::SUBCOMMAND, 0x91A8 };
inline constexpr Address CAPACITY_GAIN     = { Action::SUBCOMMAND, 0x91AC };

// Pins
inline constexpr Address TS1_CONFIG        = { Action::SUBCOMMAND, 0x92FD };

// Protections
inline constexpr Address ENABLED_PROTECTIONS_B = { Action::SUBCOMMAND, 0x9262 };
inline constexpr Address OCC_THRESHOLD     = { Action::SUBCOMMAND, 0x9280 }; // 2 mV/LSB
inline constexpr Address OCD1_THRESHOLD    = { Action::SUBCOMMAND, 0x9282 }; // 2 mV/LSB
inline constexpr Address OCD2_THRESHOLD    = { Action::SUBCOMMAND, 0x9284 }; // 2 mV/LSB
inline constexpr Address SCD_THRESHOLD     = { Action::SUBCOMMAND, 0x9286 };

// FETs
inline constexpr Address FET_OPTIONS       = { Action::SUBCOMMAND, 0x9308 };
inline constexpr Address FET_STATUS        = { Action::COMMAND,    0x7F };
inline constexpr Address ALL_FETS_ON       = { Action::SUBCOMMAND, 0x0096 };

#else
/* -------------------- Old driver ------------------------- */
inline constexpr uint16_t REG_LOWER      = 0x3E;
inline constexpr uint16_t REG_UPPER      = 0x3F;
inline constexpr uint16_t REG_DATA       = 0x40;
inline constexpr uint16_t REG_CHECKSUM   = 0x60;
inline constexpr uint16_t REG_DATALENGTH = 0x61;
inline constexpr uint8_t  SUBCOMMAND_BYTES = 4;

enum class CellReading : uint8_t
{
    CELL1 = 0x14,
    CELL2 = 0x16,
    CELL3 = 0x1A,
    CELL4 = 0x1C
};

enum class SystemReading : uint8_t
{
    PACK_V = 0x36,
    LOAD_V = 0x38
};

inline constexpr uint16_t CMD_GETCURRENT = 0x3A;
inline constexpr uint16_t CMD_TEMPERATURE_IC = 0x68;

// TODO: Protection stuff
struct ProtectionStatus
{
    bool overvoltage  = false;
    bool undervoltage = false;
};

// Internal regulator adresses
inline constexpr uint16_t REG0_CONFIG = 0x9237;
inline constexpr uint16_t REG1_CONFIG = 0x9236;

// Multifunction Pin Controls
inline constexpr uint16_t ALERT = 0x92FC;

// I2C
inline constexpr uint16_t COMM_TYPE = 0x9239;

// Vcell Mode
inline constexpr uint16_t VCELL_MODE = 0x9304;

// DEEPSLEEP/SLEEP Checks
inline constexpr uint16_t CMD_CONTROL_STATUS    = 0x00;
inline constexpr uint16_t SUBCMD_WAKE_DEEPSLEEP = 0x000E;

inline constexpr uint16_t CMD_BATTERY_STATUS = 0x12;
inline constexpr uint16_t SUBCMD_WAKE_SLEEP  = 0x009A;

// CONFIG_UPDATE
inline constexpr uint16_t SUBCMD_SET_CFGUPDATE = 0x0090;
inline constexpr uint16_t EXIT_CFGUPDATE       = 0x0092;

// CC and Digital Filters
inline constexpr uint16_t SUBCMD_RESETCHARGEACCUM = 0x0082;

// Charge
inline constexpr uint16_t SUBCMD_DASTATUS5            = 0x0075;
inline constexpr uint16_t SUBCMD_GET_INEGRATED_CHARGE = 0x0076;

// Cell Balancing
inline constexpr uint16_t BALANCE_CFG                 = 0x9335;
inline constexpr uint16_t MIN_CELL_TEMP               = 0x9336;
inline constexpr uint16_t MAX_CELL_TEMP               = 0x9337;
inline constexpr uint16_t MAX_IC_TEMP                 = 0x9338;
inline constexpr uint16_t CELL_BALANCE_INTERVAL       = 0x9339; // 20 seconds default
inline constexpr uint16_t MAX_CELLS_BALANCING         = 0x933A;
inline constexpr uint16_t CELL_BALANCE_MIN_V_CHRG     = 0x933B;
inline constexpr uint16_t CELL_BALANCE_MIN_V_DEL_CHRG = 0x933D;
inline constexpr uint16_t CELL_BALANCE_MIN_V          = 0x933F;
inline constexpr uint16_t CELL_BALANCE_MIN_DELTA      = 0x9341;
inline constexpr uint16_t CELL_BALANCE_STOP_V         = 0x9342;
inline constexpr uint16_t CB_ACTIVE_CELLS             = 0x0083;
inline constexpr uint16_t CBSTATUS1                   = 0x0085;
inline constexpr uint16_t CBSTATUS2                   = 0x0086;
inline constexpr uint16_t CB_SET_LVL                  = 0x0084;

// Protections
inline constexpr uint16_t REG_PROTECTIONS_A   = 0x9261;
inline constexpr uint16_t REG_PROTECTIONS_B   = 0x9262;
inline constexpr uint16_t REG_PROTECTIONS_CUV = 0x9275;
inline constexpr uint16_t REG_PROTECTIONS_COV = 0x9278;
inline constexpr uint16_t REG_SF_ALERT_MASK_A = 0x926F;
inline constexpr uint16_t REG_SF_ALERT_MASK_B = 0x9270;

inline constexpr uint16_t CUV_SNAPSHOT = 0x0080;
inline constexpr uint16_t COV_SNAPSHOT = 0x9270;

// OTP
inline constexpr uint16_t OTP_WR_CHECK = 0x00A0;
inline constexpr uint16_t OTP_WRITE    = 0x00A1;

// Synchronous voltage and current
inline constexpr uint16_t CMD_V_C_COUNT1 = 0x0071; // cell 1, 2, 3, 4
inline constexpr uint16_t CMD_V_C_COUNT2 = 0x0072; // cell 5

// Protections
inline constexpr uint16_t MFG_STATUS_INIT = 0x9343;

// Seafty commands
inline constexpr uint16_t CMD_SAFETY_STATUS_A = 0x02;
inline constexpr uint16_t CMD_SAFETY_STATUS_B = 0x04;
inline constexpr uint16_t CMD_ALARM_STATUS    = 0x62;
inline constexpr uint16_t DEFAULT_ALARM       = 0x926D;

// FET stuff
inline constexpr uint16_t FET_FET_OPTION     = 0x9308;
inline constexpr uint16_t SUBCMD_ALL_FETS_ON = 0x0096;

// OTP Security
enum class SecurityState : uint8_t
{
    FULL_ACCESS = 0x1,
    UNSEALED    = 0x2,
    SEALED      = 0x3,
};

inline constexpr uint16_t SECURITY_UNSEAL_FIRST  = 0x0414;
inline constexpr uint16_t SECURITY_UNSEAL_SECOND = 0x3672;
inline constexpr uint16_t FULL_ACCESS_EDIT       = 0x925D;
inline constexpr uint16_t SECURITY_FULLACESS     = 0xFFFF;

union CUV
{
    typedef struct __attribute__((packed))
    {
        uint16_t cell1_voltage; // Bytes 0-1
        uint16_t cell2_voltage; // Bytes 2-3
        uint16_t cell3_voltage; // Bytes 4-5
        uint16_t cell4_voltage; // Bytes 6-7
        uint16_t cell5_voltage; // Bytes 8-9
        uint16_t reserved[11];  // Bytes 10-31
    } bytes;
    std::array<uint8_t, 32> snapshot_undervoltages;
};
union COV
{
    typedef struct __attribute__((packed))
    {
        uint16_t cell1_voltage; // Bytes 0-1
        uint16_t cell2_voltage; // Bytes 2-3
        uint16_t cell3_voltage; // Bytes 4-5
        uint16_t cell4_voltage; // Bytes 6-7
        uint16_t cell5_voltage; // Bytes 8-9
        uint16_t reserved[11];  // Bytes 10-31
    } bytes;
    std::array<uint8_t, 32> snapshot_overvoltages;

};

#endif // defined(REFACTORED_CODE_BUILD) && REFACTORED_CODE_BUILD