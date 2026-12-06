#include <cstdint>
#include <cstring>

#include "io_telemMessage.hpp"
#include "app_crc32.hpp"

namespace
{
constexpr uint8_t MAGIC_HIGH = 0xAA;
constexpr uint8_t MAGIC_LOW  = 0x55;

} // namespace

namespace io::telemMessage
{

Header::Header(uint8_t payload_length) : magic{ MAGIC_HIGH, MAGIC_LOW }, payload_size(payload_length), crc(0) {}

// payload_length is in bytes. CRC hardware consumes 32-bit words, so we zero-pad up to a word boundary.
void TelemMessage::finalize(uint8_t boot_count)
{
    identifier.reboot_count = boot_count & 0x1F;
    const auto *payload     = reinterpret_cast<const uint8_t *>(&identifier);

    uint32_t c = app::crc32::init();
    c          = app::crc32::update(c, payload, header.payload_size);
    header.crc = app::crc32::finalize(c);
}

TelemCanMsg::TelemCanMsg(const io::CanMsg &rx_msg) : TelemMessage(TelemMessageIds::CAN)
{
    const uint32_t can_payload_size = rx_msg.dlc; // This is actually the payload length

    memset(msg.payload, 0, sizeof(msg.payload));
    memcpy(msg.payload, rx_msg.data.data(), can_payload_size);

    msg.can_id        = rx_msg.std_id;
    msg.ms_since_boot = rx_msg.timestamp;

    const uint8_t payload_size =
        static_cast<uint8_t>(sizeof(identifier) + sizeof(msg) - sizeof(msg.payload) + can_payload_size);
    header = Header(payload_size);
}

BootInfo::BootInfo(uint32_t boot_hash) : TelemMessage(TelemMessageIds::BOOTINFO)
{
    hash   = boot_hash;
    header = Header(static_cast<uint8_t>(sizeof(identifier) + sizeof(hash)));
}

NTPMsg::NTPMsg() : TelemMessage(TelemMessageIds::NTP)
{
    header = Header(static_cast<uint8_t>(sizeof(identifier)));
}

} // namespace io::telemMessage
