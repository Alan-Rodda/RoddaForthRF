// v0.9 RF-RETRY: typed return packets; existing USB serial protocol unchanged.
// USB framing: 0x00, length (1..16), exactly length raw characters.
// Other serial bytes are transmitted as one-character radio packets.
// Nano V3 ATmega328P Old Bootloader; RF24 by TMRh20.
#include <SPI.h>
#include <RF24.h>
RF24 radio(7, 8);
const uint8_t txAddress[6] = "1Node";
const uint8_t rxAddress[6] = "2Node";
const uint8_t RF_OUTPUT = 0x03;
const uint8_t RF_ECHO = 0x04;
const uint8_t APP_ACK = 0x06;
const unsigned long ACK_TIMEOUT_MS = 250;
const uint8_t MAX_ATTEMPTS = 8;
const uint8_t MAX_DATA = 16;
uint32_t txOk = 0, txFail = 0, ackTimeout = 0;
uint32_t outputPackets = 0, echoPackets = 0, invalidPackets = 0;
uint32_t duplicateReturnPackets = 0;
bool returnSeqValid = false;
uint8_t lastReturnSeq = 0;
uint32_t serialBytes = 0, serialShortWrites = 0;
// Last 64 bytes at each stage, oldest first when printed.
struct ByteTrace {
  uint8_t data[64];
  uint32_t count = 0;
  void add(uint8_t b) { data[count % 64] = b; ++count; }
  void print(const __FlashStringHelper *label) {
    Serial.print(label); Serial.print(count); Serial.print(F(": "));
    uint32_t n = count < 64 ? count : 64;
    for (uint32_t i = count - n; i < count; ++i) {
      uint8_t b = data[i % 64];
      if (b < 16) Serial.print('0');
      Serial.print(b, HEX); Serial.print(' ');
    }
    Serial.println();
  }
};
ByteTrace inputTrace, echoTrace, forwardedTrace;
uint8_t nextSequence = 1;
bool sessionReady = false;
uint8_t serialState = 0; // 0=normal, 1=length, 2=data
uint8_t serialLength = 0, serialUsed = 0;
uint8_t serialBatch[MAX_DATA];

// Consume one complete RF packet. Only a matching typed ACK confirms input.
bool receivePacket(bool waiting, uint8_t expectedSequence) {
  uint8_t width = radio.getDynamicPayloadSize();
  if (width == 0 || width > 32) { radio.flush_rx(); ++invalidPackets; return false; }
  uint8_t buf[32];
  radio.read(buf, width);
  if (width < 3 || buf[1] != width - 3) { ++invalidPackets; return false; }
  if (buf[0] == APP_ACK)
    return waiting && width == 3 && buf[2] == expectedSequence;
  if ((buf[0] == RF_OUTPUT || buf[0] == RF_ECHO) && buf[1] >= 1 && buf[1] <= MAX_DATA)
  {
    // Retries carry the same sequence; forward only the first copy.
    if (returnSeqValid && buf[2] == lastReturnSeq) {
      ++duplicateReturnPackets;
      return false;
    }
    returnSeqValid = true;
    lastReturnSeq = buf[2];
    if (buf[0] == RF_OUTPUT) ++outputPackets; else ++echoPackets;
    if (buf[0] == RF_ECHO)
      for (uint8_t i = 0; i < buf[1]; ++i) echoTrace.add(buf[3+i]);
    size_t written = Serial.write(buf + 3, buf[1]);
    if (buf[0] == RF_ECHO)
      for (size_t i = 0; i < written; ++i) forwardedTrace.add(buf[3+i]);
    serialBytes += written;
    if (written != buf[1]) ++serialShortWrites;
  } else ++invalidPackets;
  return false;
}

void drainRadio() {
  while (radio.available()) receivePacket(false, 0);
}

bool sendConfirmed(const uint8_t *packet, uint8_t size) {
  for (uint8_t attempt = 0; attempt < MAX_ATTEMPTS; ++attempt) {
    drainRadio();
    radio.stopListening();
    if (radio.write(packet, size)) ++txOk; else ++txFail;
    radio.startListening();
    unsigned long started = millis();
    while (millis() - started < ACK_TIMEOUT_MS) {
      if (radio.available() && receivePacket(true, packet[2])) return true;
    }
    ++ackTimeout;
  }
  return false;
}

void sendData(const uint8_t *data, uint8_t len) {
  for (uint8_t i = 0; i < len; ++i) inputTrace.add(data[i]);
  uint8_t packet[3 + MAX_DATA];
  packet[0] = 1; packet[1] = len; packet[2] = nextSequence;
  for (uint8_t i = 0; i < len; ++i) packet[3 + i] = data[i];
  // Retry the identical batch with identical sequence, never discard it.
  while (!sendConfirmed(packet, (uint8_t)(3 + len))) delay(100);
  ++nextSequence;
}

void setup() {
  Serial.begin(57600);
  if (!radio.begin()) while (true) delay(1000);
  radio.setChannel(76);
  radio.setDataRate(RF24_250KBPS);
  radio.setPALevel(RF24_PA_MAX);
  radio.setCRCLength(RF24_CRC_16);
  radio.setAutoAck(true);
  radio.setRetries(2, 15);
  radio.openWritingPipe(txAddress);
  radio.openReadingPipe(1, rxAddress);
  radio.enableDynamicPayloads();
  radio.startListening();
}

// Local diagnostic request: previously invalid USB frame [0,0].
// Request only when the target is idle.
void printDiagnostics() {
  Serial.write((uint8_t)0); // diagnostic start, only in response to F5
  Serial.println(F("[BRIDGE DIAGNOSTICS]"));
  Serial.print(F("TX OK: ")); Serial.println(txOk);
  Serial.print(F("TX MAX_RT: ")); Serial.println(txFail);
  Serial.print(F("APP ACK timeouts: ")); Serial.println(ackTimeout);
  Serial.print(F("Output packets: ")); Serial.println(outputPackets);
  Serial.print(F("Echo packets: ")); Serial.println(echoPackets);
  Serial.print(F("Invalid packets: ")); Serial.println(invalidPackets);
  Serial.print(F("Serial bytes queued: ")); Serial.println(serialBytes);
  Serial.print(F("Serial short writes: ")); Serial.println(serialShortWrites);
  Serial.print(F("Duplicate return packets: ")); Serial.println(duplicateReturnPackets);
  inputTrace.print(F("Bridge input bytes: "));
  echoTrace.print(F("RF echo bytes: "));
  forwardedTrace.print(F("Echo bytes queued to USB: "));
  Serial.write((uint8_t)0); // diagnostic end
}

void loop() {
  drainRadio();
  if (!sessionReady) {
    const uint8_t resetPacket[3] = {2, 0, 0};
    sessionReady = sendConfirmed(resetPacket, sizeof(resetPacket));
    if (!sessionReady) delay(250);
    return;
  }
  if (!Serial.available()) return;
  uint8_t b = (uint8_t)Serial.read();
  if (serialState == 0) {
    if (b == 0) { serialState = 1; return; }
    sendData(&b, 1);
  } else if (serialState == 1) {
    if (b == 0) { serialState = 0; printDiagnostics(); return; }
    if (b < 1 || b > MAX_DATA) { serialState = 0; return; }
    serialLength = b; serialUsed = 0; serialState = 2;
  } else {
    serialBatch[serialUsed++] = b;
    if (serialUsed == serialLength) {
      serialState = 0;
      sendData(serialBatch, serialLength);
    }
  }
}
