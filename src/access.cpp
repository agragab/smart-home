#include <Arduino.h>
#include <MFRC522.h>
#include <SPI.h>
#include <array>
#include <cstring>

#include "access.h"
#include "config.h"

namespace {

constexpr unsigned long POLL_INTERVAL_MS = 100;
constexpr byte RFID_RESET_UNUSED = 0xFF;  // RC522 RST is wired to 3.3 V.

struct AuthorizedCard {
  byte length;
  byte uid[10];
};

constexpr std::array<AuthorizedCard, 0> AUTHORIZED_CARDS{};

MFRC522 reader(PIN_RFID_SS, RFID_RESET_UNUSED);
unsigned long lastPollMs = 0;

bool isAuthorized(const MFRC522::Uid& uid) {
  for (const auto& card : AUTHORIZED_CARDS) {
    if (uid.size == card.length &&
        std::memcmp(uid.uidByte, card.uid, card.length) == 0) {
      return true;
    }
  }

  return false;
}

void logDecision(const MFRC522::Uid& uid, bool authorized) {
  Serial.printf("[M3] %s UID=", authorized ? "GRANTED" : "DENIED");

  for (byte i = 0; i < uid.size; ++i) {
    Serial.printf("%s%02X", i == 0 ? "" : ":",
                  static_cast<unsigned int>(uid.uidByte[i]));
  }

  Serial.println();
}

}  // namespace

void access_setup() {
  SPI.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI, PIN_RFID_SS);
  reader.PCD_Init();

  const byte version = reader.PCD_ReadRegister(MFRC522::VersionReg);
  Serial.printf("[M3] RC522 version register: 0x%02X\n",
                static_cast<unsigned int>(version));

  if (version == 0x00 || version == 0xFF) {
    Serial.println("[M3] Check RC522 power and SPI wiring");
  }
}

void access_update() {
  const unsigned long now = millis();
  if (now - lastPollMs < POLL_INTERVAL_MS) {
    return;
  }
  lastPollMs = now;

  if (!reader.PICC_IsNewCardPresent() || !reader.PICC_ReadCardSerial()) {
    return;
  }

  const bool authorized = isAuthorized(reader.uid);
  reader.PICC_HaltA();
  logDecision(reader.uid, authorized);
}
