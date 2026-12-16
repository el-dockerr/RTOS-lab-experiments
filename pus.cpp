// Lab 5: CCSDS Space Packet + PUS-C telecommand/telemetry, with CRC
// Build: clang++ -std=c++20 -O2 -Wall pus.cpp -o pus
#include <array>
#include <cstdint>
#include <cstdio>
#include <span>
#include <vector>

// CRC-16/CCITT (polynomial 0x1021, initial value 0xFFFF) - as required by PUS for the Packet Error Control field
std::uint16_t crc16_ccitt(std::span<const std::uint8_t> data) {
    std::uint16_t crc = 0xFFFF;
    for (std::uint8_t byte : data) {
        crc ^= static_cast<std::uint16_t>(byte) << 8;
        for (int i = 0; i < 8; ++i)
            crc = (crc & 0x8000) ? static_cast<std::uint16_t>((crc << 1) ^ 0x1021)
                                 : static_cast<std::uint16_t>(crc << 1);
    }
    return crc;
}

struct PrimaryHeader {          // 6 bytes, big endian ("network byte order")
    std::uint8_t  version = 0;  // 3 bits, always 0
    bool          isTc = true;  // 1 bit: 1 = telecommand, 0 = telemetry
    bool          hasSecHdr = true;
    std::uint16_t apid = 0;     // 11 bits: Application Process ID (who is addressed?)
    std::uint8_t  seqFlags = 3; // 2 bits: 3 = "unsegmented"
    std::uint16_t seqCount = 0; // 14 bits: packet counter
};

struct PusTc {                  // simplified PUS-C TC secondary header
    std::uint8_t  ackFlags = 0b1001; // request acceptance and completion acknowledgement
    std::uint8_t  service = 0;
    std::uint8_t  subservice = 0;
    std::uint16_t sourceId = 0;
    std::vector<std::uint8_t> appData;
};

void put16(std::vector<std::uint8_t>& b, std::uint16_t v) { b.push_back(v >> 8); b.push_back(v & 0xFF); }
std::uint16_t get16(const std::uint8_t* p) { return static_cast<std::uint16_t>((p[0] << 8) | p[1]); }

std::vector<std::uint8_t> encodeTc(const PrimaryHeader& ph, const PusTc& tc) {
    std::vector<std::uint8_t> dataField;
    dataField.push_back(static_cast<std::uint8_t>((2u << 4) | (tc.ackFlags & 0x0F))); // PUS version 2 = PUS-C
    dataField.push_back(tc.service);
    dataField.push_back(tc.subservice);
    put16(dataField, tc.sourceId);
    dataField.insert(dataField.end(), tc.appData.begin(), tc.appData.end());

    std::vector<std::uint8_t> pkt;
    put16(pkt, static_cast<std::uint16_t>((ph.version << 13) | (ph.isTc << 12) | (ph.hasSecHdr << 11) | (ph.apid & 0x7FF)));
    put16(pkt, static_cast<std::uint16_t>((ph.seqFlags << 14) | (ph.seqCount & 0x3FFF)));
    // Packet Data Length = (number of bytes in the data field incl. 2-byte CRC) - 1   <- classic pitfall!
    put16(pkt, static_cast<std::uint16_t>(dataField.size() + 2 - 1));
    pkt.insert(pkt.end(), dataField.begin(), dataField.end());
    put16(pkt, crc16_ccitt(pkt));
    return pkt;
}

enum class DecodeError { Ok, TooShort, LengthMismatch, BadCrc, NotTc };

DecodeError decodeTc(std::span<const std::uint8_t> pkt, PrimaryHeader& ph, PusTc& tc) {
    if (pkt.size() < 6 + 5 + 2) return DecodeError::TooShort;
    const std::uint16_t w0 = get16(&pkt[0]), w1 = get16(&pkt[2]), len = get16(&pkt[4]);
    if (pkt.size() != 6u + len + 1u) return DecodeError::LengthMismatch;
    if (crc16_ccitt(pkt.first(pkt.size() - 2)) != get16(&pkt[pkt.size() - 2])) return DecodeError::BadCrc;
    ph.version = w0 >> 13; ph.isTc = (w0 >> 12) & 1; ph.hasSecHdr = (w0 >> 11) & 1; ph.apid = w0 & 0x7FF;
    ph.seqFlags = w1 >> 14; ph.seqCount = w1 & 0x3FFF;
    if (!ph.isTc) return DecodeError::NotTc;
    tc.ackFlags = pkt[6] & 0x0F; tc.service = pkt[7]; tc.subservice = pkt[8]; tc.sourceId = get16(&pkt[9]);
    tc.appData.assign(pkt.begin() + 11, pkt.end() - 2);
    return DecodeError::Ok;
}

void hexdump(const char* label, std::span<const std::uint8_t> b) {
    std::printf("%-10s", label);
    for (auto x : b) std::printf("%02X ", x);
    std::printf("\n");
}

int main() {
    const std::array<std::uint8_t, 9> check{'1','2','3','4','5','6','7','8','9'};
    std::printf("CRC self-test: 0x%04X (expected 0x29B1)\n", crc16_ccitt(check));

    // TC(17,1) = "Are you alive?" to APID 0x42
    PrimaryHeader ph; ph.apid = 0x42; ph.seqCount = 7;
    PusTc tc; tc.service = 17; tc.subservice = 1; tc.sourceId = 1;
    auto pkt = encodeTc(ph, tc);
    hexdump("TC(17,1):", pkt);

    PrimaryHeader rph; PusTc rtc;
    auto err = decodeTc(pkt, rph, rtc);
    std::printf("Decoded: err=%d APID=0x%03X seq=%u Service=(%u,%u)\n",
                static_cast<int>(err), rph.apid, rph.seqCount, rtc.service, rtc.subservice);
    if (err == DecodeError::Ok && rtc.service == 17 && rtc.subservice == 1)
        std::printf("On-board software replies: TM(17,2) \"I am alive\"\n");

    // Simulate radiation: one bit flips
    pkt[8] ^= 0x04;
    err = decodeTc(pkt, rph, rtc);
    std::printf("After bit flip: err=%d (%s)\n", static_cast<int>(err),
                err == DecodeError::BadCrc ? "CRC detects the error, TC is rejected" : "UNDETECTED!");
    return 0;
}
