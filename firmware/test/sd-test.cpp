#include <Arduino.h>
#include <SPI.h>
#include <SD.h>

#define SD_CS   5
#define SD_SCK  18
#define SD_MISO 19
#define SD_MOSI 23

const char* TEST_FILE = "/sdtest.txt";

void fail(const char* step, const char* hint) {
    Serial.printf("FAIL at: %s\n", step);
    Serial.printf("Hint: %s\n", hint);
    while (true) delay(1000);
}

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("\nSD CARD TEST");

    // 1. Init
    SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
    if (!SD.begin(SD_CS)) {
        fail("SD.begin",
             "check wiring (MISO/MOSI swap is common), power, FAT32 format, card seated");
    }
    Serial.println("1. SD.begin OK");

    // 2. Card info
    uint8_t type = SD.cardType();
    if (type == CARD_NONE) fail("cardType", "no card detected");
    const char* typeName = type == CARD_MMC  ? "MMC"  :
                           type == CARD_SD   ? "SDSC" :
                           type == CARD_SDHC ? "SDHC" : "UNKNOWN";
    Serial.printf("2. Card type: %s, size: %llu MB\n",
                  typeName, SD.cardSize() / (1024 * 1024));

    // 3. Write
    File f = SD.open(TEST_FILE, FILE_WRITE);
    if (!f) fail("open for write", "card may be read-only or not FAT32");
    f.println("hello from esp32");
    f.close();
    Serial.println("3. Write OK");

    // 4. Append
    f = SD.open(TEST_FILE, FILE_APPEND);
    if (!f) fail("open for append", "unexpected, try reformatting the card");
    f.println("second line");
    f.close();
    Serial.println("4. Append OK");

    // 5. Read back
    f = SD.open(TEST_FILE, FILE_READ);
    if (!f) fail("open for read", "file did not persist");
    Serial.println("5. Read back:");
    while (f.available()) Serial.write(f.read());
    f.close();

    // 6. List root
    File root = SD.open("/");
    Serial.println("6. Root directory:");
    File entry = root.openNextFile();
    while (entry) {
        Serial.printf("   %s (%u bytes)\n", entry.name(), (unsigned)entry.size());
        entry = root.openNextFile();
    }
    root.close();

    // 7. Cleanup
    SD.remove(TEST_FILE);
    Serial.println("7. Test file removed");

    Serial.println("\nALL TESTS PASSED");
}

void loop() {}