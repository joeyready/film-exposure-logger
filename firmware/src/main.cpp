#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>
#include <SPI.h>
#include <SD.h>
#include <sd_diskio.h>
#include <ff.h>
#include <vector>

#define VERSION "0.5"   // shown in ABOUT; keep the simulator's the same

// OLED
#define OLED_SDA 21
#define OLED_SCL 22

U8G2_SSD1309_128X64_NONAME0_F_HW_I2C display(U8G2_R0, U8X8_PIN_NONE);

// SD
#define SD_CS   5
#define SD_SCK  18
#define SD_MISO 19
#define SD_MOSI 23
const char* LOG_FILE   = "/exposures.csv";
const char* ROLLS_FILE = "/rolls.csv";
const char* LOG_TMP    = "/exposures.tmp";   // used while rewriting the log
const char* LOG_BAK    = "/exposures.bak";
bool sdReady = false;
bool cardFound = false;    // a card answers, even if it can't be read
bool cardLoaded = false;   // rolls have been read from a card since power-on

#define WELCOME_MS 2000   // how long the welcome screen stays up

// Buttons
#define BUTTON_1 13  // left
#define BUTTON_2 14  // right
#define BUTTON_3 25  // down (-1)
#define BUTTON_4 26  // up (+1)
#define BUTTON_5 27  // MENU (main) / BACK (menus)
#define BUTTON_6 32  // SHOT (main) / OK (menus)

// Exposure settings
int selectedSetting = 0;   // 0 = shutter, 1 = aperture (ISO is set per roll)

const char* shutters[]  = {"B", "30s", "15s", "8s", "4s", "2s", "1s", "1/2", "1/4", "1/8", "1/15", "1/30", "1/60", "1/125", "1/250", "1/500", "1/1000", "1/2000", "1/4000", "1/8000"};
const char* apertures[] = {"f/1", "f/1.2", "f/1.4", "f/1.8", "f/2", "f/2.8", "f/4", "f/5.6", "f/8", "f/11", "f/16", "f/22", "f/32"};
const int   isoValues[] = {50, 100, 200, 400, 800, 1600, 3200};
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define DEFAULT_ISO 400

int shutterIndex = 13;   // 1/125
int apertureIndex = 7;   // f/5.6
int isoIndex = 3;        // ISO choice in the NEW ROLL screen (400)

// Screen sleep, counted from the last time a button was down
#define DIM_AFTER_MS   30000UL    // 30 seconds
#define OFF_AFTER_MS  120000UL    // 2 minutes
#define CONTRAST_NORMAL 0x6F      // the display's own default
#define CONTRAST_DIM    1
enum ScreenState { SCREEN_ON, SCREEN_DIM, SCREEN_OFF };
ScreenState screenState = SCREEN_ON;
unsigned long lastActivity = 0;
bool wakePress[6] = {false, false, false, false, false, false};   // ignored until let go

// Debounce: a button only changes state after its pin has been steady this long
#define DEBOUNCE_MS 30

bool lastStates[6] = {HIGH, HIGH, HIGH, HIGH, HIGH, HIGH};   // debounced
bool rawStates[6]  = {HIGH, HIGH, HIGH, HIGH, HIGH, HIGH};   // last pin reading
unsigned long rawChangedAt[6] = {0, 0, 0, 0, 0, 0};

// Rolls
#define MAX_ROLLS 99    // open and ended together; roll numbers stop at R99
#define MAX_FRAMES 99   // per roll
#define NICK_LEN 12
struct Roll {
    char id[8];
    int nextFrame;
    int iso;
    bool active;
    char nick[NICK_LEN + 1];
};

Roll rolls[MAX_ROLLS];
int rollCount = 0;
int currentRoll = -1;

// UI modes
enum Mode { MODE_MAIN, MODE_MENU, MODE_PICK_ROLL, MODE_CONFIRM_END, MODE_CONFIRM_UNDO, MODE_NEW_ROLL, MODE_NICKNAME, MODE_VIEW_SHOTS, MODE_EDIT_SHOT, MODE_SAVE_FAILED, MODE_NO_CARD, MODE_FORMAT, MODE_PAST_ROLLS, MODE_SNAKE, MODE_ABOUT, MODE_ROLLS_FULL };
Mode mode = MODE_MAIN;

// Roll nickname entry (no commas, so the CSV can't break)
const char NICK_CHARS[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-+./";
#define NICK_CHARS_COUNT ((int)sizeof(NICK_CHARS) - 1)
char nickBuf[NICK_LEN + 1];
int nickCursor = 0;
bool editingNick = false;   // true = editing the current roll, false = naming a new one

void initNickEntry(const char* nick = "") {
    memset(nickBuf, ' ', NICK_LEN);
    memcpy(nickBuf, nick, min(strlen(nick), (size_t)NICK_LEN));
    nickBuf[NICK_LEN] = '\0';
    nickCursor = 0;
}

bool nickIsBlank() {
    for (int i = 0; i < NICK_LEN; i++) if (nickBuf[i] != ' ') return false;
    return true;
}

// Copy of the nickname without trailing spaces (out must hold NICK_LEN + 1)
void getTrimmedNick(char* out) {
    int n = NICK_LEN;
    while (n > 0 && nickBuf[n - 1] == ' ') n--;
    memcpy(out, nickBuf, n);
    out[n] = '\0';
}

// Hold-to-repeat (UP/DOWN only)
#define REPEAT_DELAY_MS   400   // hold this long before repeating starts
#define REPEAT_SLOW_MS    150   // interval for the first repeats
#define REPEAT_FAST_MS     60   // interval once you've held a while
#define REPEAT_ACCEL_AFTER  8   // number of slow repeats before speeding up

unsigned long nextRepeatAt[6] = {0, 0, 0, 0, 0, 0};
int repeatCount[6] = {0, 0, 0, 0, 0, 0};

// Only buttons 3 and 4 (index 2 and 3), and only on screens that clamp at the ends.
// SHOT, MENU, OK and BACK never repeat, so SHOT can't double-log a frame.
bool isRepeatable(int i) {
    if (i != 2 && i != 3) return false;
    return mode == MODE_MAIN || mode == MODE_NEW_ROLL || mode == MODE_NICKNAME ||
           mode == MODE_VIEW_SHOTS || mode == MODE_EDIT_SHOT || mode == MODE_PAST_ROLLS ||
           mode == MODE_PICK_ROLL;
}

void openSwitchRoll();
void openNewRoll();
void openEditName();
void openEndRoll();
void openReviewRoll();
void openPastRolls();
void openUndo();
void openFormatCard();
void openFilmSnake();
void openAbout();

// The main menu, top to bottom. Move a line to move the item; each name
// carries its own action, so nothing else needs to change.
struct MenuItem {
    const char* name;      // 14 characters max
    void (*open)();
};
const MenuItem menuItems[] = {
    {"UNDO LAST SHOT", openUndo},
    {"REVIEW ROLL",    openReviewRoll},
    {"SWITCH ROLL",    openSwitchRoll},
    {"NEW ROLL",       openNewRoll},
    {"END ROLL",       openEndRoll},
    {"EDIT ROLL NAME", openEditName},
    {"PAST ROLLS",     openPastRolls},
    {"FORMAT CARD",    openFormatCard},
    {"FILM SNAKE",     openFilmSnake},
    {"ABOUT",          openAbout},
};
const int MENU_COUNT = COUNT(menuItems);
const int MENU_PAGE_SIZE = 4;
int menuIndex = 0;
int pickIndex = 0;
int pickTop = 0;   // first visible roll in SWITCH ROLL
// Shown at random when a shot can't be saved (17 characters max)
const char* saveFailedJokes[] = {"NEGATIVE, CAPTAIN", "I'VE BEEN FRAMED", "IT DIDN'T CLICK"};
int jokeIndex = 0;
unsigned long shotTime = 0;   // uptime when SHOT was pressed

// FORMAT CARD: OK must be held down this long
#define FORMAT_HOLD_MS 3000
bool formatHolding = false;
unsigned long formatHoldStart = 0;
unsigned long formatHeld = 0;      // how long OK has been down, for the progress bar
Mode formatReturn = MODE_MENU;     // where BACK goes

int aboutTop = 0;                  // first visible line in ABOUT

bool undoFailed = false;   // shows an error on the undo screen

// REVIEW ROLL / PAST ROLLS: one roll's saved shots, oldest first
#define SHOT_ROWS 4        // rows visible at once
int reviewRoll = -1;       // index in rolls[] of the roll being looked at
struct ShotRow {
    int frame;
    char shutter[8];
    char aperture[8];
};
std::vector<ShotRow> shots;
int pastCursor = 0;        // selected ended roll, newest first
int pastTop = 0;           // first visible ended roll
int shotCursor = 0;        // selected shot
int shotTop = 0;           // first visible shot
bool shotsFailed = false;  // the log couldn't be read

// Editing a saved shot. An index of -1 keeps a logged value that isn't in our lists.
int editSetting = 0;       // 0 = shutter, 1 = aperture
int editShutter = -1;
int editAperture = -1;
bool editFailed = false;   // the change couldn't be saved

// ---------- Roll helpers ----------

int findRoll(const char* id) {
    for (int i = 0; i < rollCount; i++)
        if (strcmp(rolls[i].id, id) == 0) return i;
    return -1;
}

int addRoll(const char* id, int iso = DEFAULT_ISO, const char* nick = "") {
    if (rollCount >= MAX_ROLLS) return -1;
    strncpy(rolls[rollCount].id, id, 7);
    rolls[rollCount].id[7] = '\0';
    rolls[rollCount].nextFrame = 1;
    rolls[rollCount].iso = iso;
    rolls[rollCount].active = true;
    strncpy(rolls[rollCount].nick, nick, NICK_LEN);
    rolls[rollCount].nick[NICK_LEN] = '\0';
    return rollCount++;
}

bool rollFull(int i) { return rolls[i].nextFrame > MAX_FRAMES; }

bool rollListFull() { return rollCount >= MAX_ROLLS; }

int activeCount() {
    int n = 0;
    for (int i = 0; i < rollCount; i++) if (rolls[i].active) n++;
    return n;
}

// index into rolls[] of the nth active roll, or -1
int nthActive(int n) {
    for (int i = 0; i < rollCount; i++) {
        if (rolls[i].active) {
            if (n == 0) return i;
            n--;
        }
    }
    return -1;
}

bool remountCard();

int pastCount() { return rollCount - activeCount(); }

int totalShots() {
    int n = 0;
    for (int i = 0; i < rollCount; i++) n += rolls[i].nextFrame - 1;
    return n;
}

// index into rolls[] of the nth ended roll, newest first, or -1
int nthPast(int n) {
    for (int i = rollCount - 1; i >= 0; i--)
        if (!rolls[i].active && n-- == 0) return i;
    return -1;
}

// iso > 0 is written as a third column, a non-empty nick as a fourth
bool appendRollEvent(const char* id, const char* event, int iso = 0, const char* nick = "") {
    if (cardLoaded && !sdReady) remountCard();   // the card may be back after a failure
    if (!sdReady) return false;
    File f = SD.open(ROLLS_FILE, FILE_APPEND);
    if (!f) return false;
    if (iso > 0 && nick[0]) f.printf("%s,%s,%d,%s\n", id, event, iso, nick);
    else if (iso > 0)       f.printf("%s,%s,%d\n", id, event, iso);
    else                    f.printf("%s,%s\n", id, event);
    f.close();
    return true;
}

bool createRoll(int iso, const char* nick = "") {
    char id[8];
    int n;
    for (n = 1; n < 100; n++) {
        snprintf(id, sizeof(id), "R%02d", n);
        if (findRoll(id) < 0) break;
    }
    int idx = addRoll(id, iso, nick);
    if (idx < 0) return false;  // roll list full
    if (!appendRollEvent(id, "started", iso, nick)) Serial.println("ROLL EVENT NOT SAVED");
    currentRoll = idx;
    return true;
}

// Change the current roll's nickname (blank removes it)
void renameCurrentRoll(const char* nick) {
    if (currentRoll < 0) return;
    Roll& r = rolls[currentRoll];
    if (strcmp(r.nick, nick) == 0) return;   // unchanged
    strncpy(r.nick, nick, NICK_LEN);
    r.nick[NICK_LEN] = '\0';
    if (!appendRollEvent(r.id, "renamed", r.iso, r.nick))
        Serial.println("ROLL EVENT NOT SAVED");
}

void endCurrentRoll() {
    if (currentRoll < 0) return;
    rolls[currentRoll].active = false;
    if (!appendRollEvent(rolls[currentRoll].id, "ended"))
        Serial.println("ROLL EVENT NOT SAVED");
    currentRoll = nthActive(0);
    if (currentRoll < 0) createRoll(isoValues[isoIndex]);  // always keep one roll open
}

// ---------- SD ----------

bool initSD() {
    SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
    if (!SD.begin(SD_CS)) return false;

    // Power was lost in the middle of a log rewrite: put the original log back
    if (!SD.exists(LOG_FILE) && SD.exists(LOG_BAK) && !SD.rename(LOG_BAK, LOG_FILE)) return false;

    if (!SD.exists(LOG_FILE)) {
        File f = SD.open(LOG_FILE, FILE_WRITE);
        if (!f) return false;
        f.println("roll,frame,shutter,aperture,iso,uptime_ms");
        f.close();
    }
    if (!SD.exists(ROLLS_FILE)) {
        File f = SD.open(ROLLS_FILE, FILE_WRITE);
        if (!f) return false;
        f.println("roll,event,iso, nickname");
        f.close();
    }
    return true;
}

// SD.begin() only says that it failed. Send the card a reset command (CMD0)
// to tell an empty slot from a card that can't be read.
bool cardAnswers() {
    pinMode(SD_CS, OUTPUT);
    SPI.beginTransaction(SPISettings(400000, MSBFIRST, SPI_MODE0));
    digitalWrite(SD_CS, HIGH);
    for (int i = 0; i < 20; i++) SPI.transfer(0xFF);
    digitalWrite(SD_CS, LOW);
    const uint8_t cmd0[] = {0x40, 0, 0, 0, 0, 0x95};
    for (uint8_t b : cmd0) SPI.transfer(b);
    uint8_t reply = 0xFF;
    for (int i = 0; i < 10 && (reply & 0x80); i++) reply = SPI.transfer(0xFF);
    digitalWrite(SD_CS, HIGH);
    SPI.transfer(0xFF);
    SPI.endTransaction();
    return reply == 0x01;
}

int indexOfValue(const char* const* list, int count, const char* value) {
    for (int i = 0; i < count; i++) if (strcmp(list[i], value) == 0) return i;
    return -1;
}

// Settings of the last shot in the log, or -1 if unknown
int lastLoggedShutter = -1;
int lastLoggedAperture = -1;

// row = roll,frame,shutter,aperture,iso,uptime_ms
void readLastSettings(const String& row) {
    int c1 = row.indexOf(',');
    int c2 = row.indexOf(',', c1 + 1);
    int c3 = row.indexOf(',', c2 + 1);
    int c4 = row.indexOf(',', c3 + 1);
    if (c1 < 0 || c2 < 0 || c3 < 0 || c4 < 0) return;
    lastLoggedShutter  = indexOfValue(shutters, COUNT(shutters), row.substring(c2 + 1, c3).c_str());
    lastLoggedAperture = indexOfValue(apertures, COUNT(apertures), row.substring(c3 + 1, c4).c_str());
}

// Dial in the last logged shot. Not part of loadRolls(), which can also run while
// a shot is being saved and must not change what's dialed in.
void useLastSettings() {
    if (lastLoggedShutter >= 0)  shutterIndex  = lastLoggedShutter;
    if (lastLoggedAperture >= 0) apertureIndex = lastLoggedAperture;
}

// Rebuild roll list and frame counters from the card
void loadRolls() {
    char lastId[8] = "";

    File f = SD.open(ROLLS_FILE, FILE_READ);
    if (f) {
        while (f.available()) {
            String line = f.readStringUntil('\n');
            line.trim();
            int c = line.indexOf(',');
            if (c < 1) continue;
            String id = line.substring(0, c);
            String rest = line.substring(c + 1);   // "started,400" or "ended"
            if (id == "roll") continue;            // header

            int c2 = rest.indexOf(',');
            String ev = (c2 >= 0) ? rest.substring(0, c2) : rest;
            int iso = (c2 >= 0) ? rest.substring(c2 + 1).toInt() : 0;
            if (iso <= 0) iso = DEFAULT_ISO;       // older rolls had no ISO

            String nick = "";
            if (c2 >= 0) {
                int c3 = rest.indexOf(',', c2 + 1);
                if (c3 >= 0) nick = rest.substring(c3 + 1);   // older rows have no nickname
            }

            int idx = findRoll(id.c_str());
            if (ev == "started") {
                if (idx < 0) addRoll(id.c_str(), iso, nick.c_str());
            } else if (ev == "renamed") {
                if (idx < 0) addRoll(id.c_str(), iso, nick.c_str());
                else {
                    strncpy(rolls[idx].nick, nick.c_str(), NICK_LEN);
                    rolls[idx].nick[NICK_LEN] = '\0';
                }
            } else if (ev == "ended" && idx >= 0) {
                rolls[idx].active = false;
            }
        }
        f.close();
    }

    f = SD.open(LOG_FILE, FILE_READ);
    if (f) {
        String lastRow;
        while (f.available()) {
            String line = f.readStringUntil('\n');
            line.trim();
            int c1 = line.indexOf(',');
            int c2 = line.indexOf(',', c1 + 1);
            if (c1 < 1 || c2 < 0) continue;
            String id = line.substring(0, c1);
            int frame = line.substring(c1 + 1, c2).toInt();
            if (frame < 1) continue;  // header or junk
            int idx = findRoll(id.c_str());
            if (idx < 0) idx = addRoll(id.c_str());
            if (idx < 0) continue;
            if (frame >= rolls[idx].nextFrame) rolls[idx].nextFrame = frame + 1;
            strncpy(lastId, id.c_str(), 7);
            lastId[7] = '\0';
            lastRow = line;
        }
        f.close();
        readLastSettings(lastRow);
    }

    cardLoaded = true;

    // Resume the roll you last shot, if it's still open
    int idx = findRoll(lastId);
    if (idx >= 0 && rolls[idx].active) currentRoll = idx;
}

void ensureRoll() {
    if (currentRoll < 0 || !rolls[currentRoll].active) currentRoll = nthActive(0);
    if (currentRoll < 0 && !createRoll(isoValues[isoIndex])) {
        currentRoll = rollCount - 1;    // no room for a new roll: reopen the last one
        rolls[currentRoll].active = true;
    }
}

// Mount the card again after a failure
bool remountCard() {
    SD.end();
    sdReady = initSD();
    if (sdReady && !cardLoaded) {
        // First card since power-on: use its rolls, so this shot can't be
        // logged over frames that are already on it
        rollCount = 0;
        currentRoll = -1;
        loadRolls();
        ensureRoll();
    }
    return sdReady;
}

// Erase the whole card and put an empty FAT file system on it. SD.h can only
// format a card it can't mount, so this calls the library underneath it.
bool formatCard() {
    SD.end();
    sdReady = false;
    uint8_t drive = sdcard_init(SD_CS, &SPI, 4000000);
    if (drive == 0xFF) return false;

    FRESULT result = FR_NOT_ENOUGH_CORE;
    size_t size = 16384;               // a bigger buffer formats faster
    void* work = malloc(size);
    if (!work) work = malloc(size = FF_MAX_SS);
    if (work) {
        const char path[] = {(char)('0' + drive), ':', '\0'};
        result = f_mkfs(path, FM_ANY, 0, work, size);
        free(work);
    }
    sdcard_uninit(drive);
    Serial.printf("FORMAT RESULT %d\n", (int)result);
    return result == FR_OK;
}

bool logEndsWith(const String& text) {
    File f = SD.open(LOG_FILE, FILE_READ);
    if (!f) return false;
    bool ok = f.size() >= text.length() && f.seek(f.size() - text.length());
    for (size_t i = 0; ok && i < text.length(); i++) ok = f.read() == (uint8_t)text[i];
    f.close();
    return ok;
}

// Save the current shot. True only once the row has been read back from the card.
bool logFrame() {
    if (!sdReady || currentRoll < 0 || !SD.exists(LOG_FILE)) return false;

    char buf[80];
    snprintf(buf, sizeof(buf), "%s,%d,%s,%s,%d,%lu\n",
             rolls[currentRoll].id,
             rolls[currentRoll].nextFrame,
             shutters[shutterIndex],
             apertures[apertureIndex],
             rolls[currentRoll].iso,
             shotTime);
    String row = buf;
    if (logEndsWith(row)) return true;   // an earlier try did get through

    // If a failed write left half a row behind, start on a fresh line
    bool freshLine = logEndsWith("\n");
    File f = SD.open(LOG_FILE, FILE_APPEND);
    if (!f) return false;
    if (!freshLine) f.print("\n");
    f.print(row);
    f.close();
    return logEndsWith(row);
}

// Copy the log to LOG_TMP with the bytes in [cutStart, cutEnd) replaced
bool copyLogReplacing(size_t cutStart, size_t cutEnd, const String& replacement) {
    File in = SD.open(LOG_FILE, FILE_READ);
    if (!in) return false;
    File out = SD.open(LOG_TMP, FILE_WRITE);
    if (!out) { in.close(); return false; }

    const size_t size = in.size();
    uint8_t buf[512];
    size_t pos = 0;
    bool ok = true;
    while (ok && pos < size) {
        if (pos == cutStart) {
            pos = cutEnd;
            ok = out.print(replacement) == replacement.length() && in.seek(pos);
            continue;
        }
        size_t want = min(sizeof(buf), (pos < cutStart ? cutStart : size) - pos);
        size_t got = in.read(buf, want);
        ok = got == want && out.write(buf, got) == got;
        pos += got;
    }
    in.close();
    out.close();
    if (!ok) return false;

    // Check what actually reached the card before the original is replaced
    File check = SD.open(LOG_TMP, FILE_READ);
    if (!check) return false;
    ok = check.size() == size - (cutEnd - cutStart) + replacement.length();
    check.close();
    return ok;
}

// Rewrite the last row for this roll and frame with new settings, or delete
// it if shutter is null. Deleting a row that was never saved counts as success.
bool rewriteLoggedFrame(const char* id, int frame, const char* shutter, const char* aperture) {
    File f = SD.open(LOG_FILE, FILE_READ);
    if (!f) return false;

    char prefix[24];
    snprintf(prefix, sizeof(prefix), "%s,%d,", id, frame);
    bool found = false;
    size_t cutStart = 0, cutEnd = 0;
    String oldRow;
    while (f.available()) {
        size_t start = f.position();
        String line = f.readStringUntil('\n');
        if (line.startsWith(prefix)) {
            found = true;
            cutStart = start;
            cutEnd = f.position();
            oldRow = line;
        }
    }
    bool readAll = f.position() == f.size();
    f.close();
    if (!readAll) return false;
    if (!found) return shutter == nullptr;

    String newRow = "";
    if (shutter) {
        // Keep everything after the aperture (ISO and uptime) as it was
        int c3 = oldRow.indexOf(',', strlen(prefix));
        int c4 = (c3 < 0) ? -1 : oldRow.indexOf(',', c3 + 1);
        if (c4 < 0) return false;
        newRow = String(prefix) + shutter + "," + aperture + oldRow.substring(c4);
        if (cutEnd - cutStart > oldRow.length()) newRow += "\n";
    }
    if (!copyLogReplacing(cutStart, cutEnd, newRow)) return false;

    // Swap the files, keeping the original until the new one is in place
    if (SD.exists(LOG_BAK)) SD.remove(LOG_BAK);
    if (!SD.rename(LOG_FILE, LOG_BAK)) return false;
    if (!SD.rename(LOG_TMP, LOG_FILE)) {
        // If the original can't be restored either, stop logging; initSD() recovers it
        if (!SD.rename(LOG_BAK, LOG_FILE)) sdReady = false;
        return false;
    }
    SD.remove(LOG_BAK);
    return true;
}

// Undo the current roll's most recent shot and step its counter back
bool undoLastShot() {
    if (currentRoll < 0 || rolls[currentRoll].nextFrame <= 1) return false;
    Roll& r = rolls[currentRoll];
    // If no card has been used yet nothing was saved, so only the counter needs undoing
    if (cardLoaded && !sdReady && !remountCard()) return false;
    if (cardLoaded && !rewriteLoggedFrame(r.id, r.nextFrame - 1, nullptr, nullptr)) return false;
    r.nextFrame--;
    return true;
}

// Scroll a list just enough to show the selected row
void keepVisible(int cursor, int& top) {
    if (cursor < top) top = cursor;
    if (cursor >= top + SHOT_ROWS) top = cursor - SHOT_ROWS + 1;
}

// Select a shot (clamped to the list) and scroll just enough to show it
void selectShot(int n) {
    shotCursor = max(0, min(n, (int)shots.size() - 1));
    keepVisible(shotCursor, shotTop);
}

// Read the shots of the roll being looked at from the card
void loadShots() {
    shots.clear();
    shotsFailed = true;
    if (cardLoaded && !sdReady) remountCard();
    if (!sdReady || reviewRoll < 0) return;
    File f = SD.open(LOG_FILE, FILE_READ);
    if (!f) return;

    char prefix[12];
    snprintf(prefix, sizeof(prefix), "%s,", rolls[reviewRoll].id);
    while (f.available()) {
        String line = f.readStringUntil('\n');
        if (!line.startsWith(prefix)) continue;
        // roll,frame,shutter,aperture,iso,uptime_ms
        int c1 = line.indexOf(',');
        int c2 = line.indexOf(',', c1 + 1);
        int c3 = line.indexOf(',', c2 + 1);
        int c4 = line.indexOf(',', c3 + 1);
        if (c2 < 0 || c3 < 0 || c4 < 0) continue;
        ShotRow s;
        s.frame = line.substring(c1 + 1, c2).toInt();
        if (s.frame < 1) continue;
        snprintf(s.shutter, sizeof(s.shutter), "%s", line.substring(c2 + 1, c3).c_str());
        snprintf(s.aperture, sizeof(s.aperture), "%s", line.substring(c3 + 1, c4).c_str());
        shots.push_back(s);
    }
    shotsFailed = f.position() != f.size();
    f.close();
    if (shotsFailed) shots.clear();
}

ShotRow& selectedShot() { return shots[shotCursor]; }
const char* editedShutter()  { return editShutter < 0 ? selectedShot().shutter : shutters[editShutter]; }
const char* editedAperture() { return editAperture < 0 ? selectedShot().aperture : apertures[editAperture]; }

void startShotEdit() {
    editSetting = 0;
    editFailed = false;
    editShutter  = indexOfValue(shutters, COUNT(shutters), selectedShot().shutter);
    editAperture = indexOfValue(apertures, COUNT(apertures), selectedShot().aperture);
}

bool saveShotEdit() {
    const ShotRow& s = selectedShot();
    if (strcmp(editedShutter(), s.shutter) == 0 && strcmp(editedAperture(), s.aperture) == 0)
        return true;   // unchanged
    return sdReady && rewriteLoggedFrame(rolls[reviewRoll].id, s.frame, editedShutter(), editedAperture());
}

// ---------- Display ----------

// Title plus rule; the rule stops at the right-column divider (x=106)
void drawHeader(const char* title) {
    display.setFont(u8g2_font_6x10_tf);
    display.drawStr(0, 9, title);
    display.drawHLine(0, 12, 106);
}

// Arrow glyphs drawn as small triangles (cx = center x)
void drawArrow(char dir, int cx) {
    if (dir == 'L') display.drawTriangle(cx - 3, 58, cx + 2, 55, cx + 2, 61);
    if (dir == 'R') display.drawTriangle(cx + 3, 58, cx - 2, 55, cx - 2, 61);
    if (dir == 'U') display.drawTriangle(cx - 3, 61, cx + 3, 61, cx, 55);
    if (dir == 'D') display.drawTriangle(cx - 3, 55, cx + 3, 55, cx, 61);
}

// Draw a word one letter per line (y = baseline of the first letter)
void drawVertical(const char* word, int x, int y) {
    char s[2] = {0, 0};
    for (int i = 0; word[i]; i++) {
        s[0] = word[i];
        display.drawStr(x, y + i * 7, s);
    }
}

// Right column: full-height divider, separator, and labels for buttons 5 and 6
void drawSideLabels(const char* top, const char* bottom) {
    display.drawVLine(106, 0, 64);
    display.drawHLine(106, 32, 22);
    display.setFont(u8g2_font_5x7_tf);
    drawVertical(top, 114, 9);

    // Two-letter labels (OK) sit one letter lower than four-letter ones (SHOT)
    int bottomY = (strlen(bottom) == 2) ? 48 : 41;
    drawVertical(bottom, 114, bottomY);
}

// top/bottom = labels for buttons 5 and 6
// allArrows = true on the main screen (4 arrows), false in menus (up/down only)
void drawControls(const char* top, const char* bottom, bool allArrows) {
    if (allArrows) {
        drawArrow('L', 13);
        drawArrow('R', 39);
    }
    drawArrow('D', 65);
    drawArrow('U', 91);
    drawSideLabels(top, bottom);
}

void drawMain() {
    drawHeader(rolls[currentRoll].nick[0] ? rolls[currentRoll].nick : "FILM LOGGER");

    char frameText[28];
    if (rollFull(currentRoll))
        snprintf(frameText, sizeof(frameText), "FULL / Roll %s", rolls[currentRoll].id + 1);
    else
        snprintf(frameText, sizeof(frameText), "Shot %02d / Roll %s",
                 rolls[currentRoll].nextFrame, rolls[currentRoll].id + 1);
    display.setFont(u8g2_font_6x13B_tf);
    display.drawStr(0, 26, frameText);

    // Setting labels
    display.setFont(u8g2_font_5x7_tf);
    display.drawStr(6, 37, "SHTR");
    display.drawStr(44, 37, "APTR");
    display.drawStr(81, 37, "ISO");

    // Setting values
    display.setFont(u8g2_font_6x10_tf);
    display.drawStr(0, 48, shutters[shutterIndex]);
    display.drawStr(39, 48, apertures[apertureIndex]);

    // ISO comes from the roll and can't be edited here
    char isoText[8];
    sprintf(isoText, "%d", rolls[currentRoll].iso);
    display.drawStr(80, 48, isoText);

    // Selection underline (shutter or aperture only)
    display.drawHLine(selectedSetting == 0 ? 0 : 39, 50, 36);

    drawControls("MENU", "SHOT", true);
}

// Arrows right of the rows hint at more items above / below
void drawScrollHints(bool above, bool below) {
    if (above) display.drawTriangle(97, 22, 103, 22, 100, 16);
    if (below) display.drawTriangle(97, 44, 103, 44, 100, 50);
}

// One line of a list; the selected one is black on white
void drawRow(int row, const char* text, bool selected) {
    int y = 23 + row * 9;
    display.setFont(u8g2_font_6x10_tf);
    display.setFontMode(1);              // no background behind letters
    if (selected) {
        display.drawBox(0, y - 8, 96, 9);
        display.setDrawColor(0);
    }
    display.drawStr(2, y, text);
    display.setDrawColor(1);
    display.setFontMode(0);
}

// A roll in SWITCH ROLL / PAST ROLLS: id, name (or ISO) and shots taken
void drawRollRow(int row, int i, bool selected) {
    const Roll& r = rolls[i];
    char name[NICK_LEN + 1], line[32];
    if (r.nick[0]) snprintf(name, sizeof(name), "%s", r.nick);
    else           snprintf(name, sizeof(name), "ISO %d", r.iso);
    snprintf(line, sizeof(line), "%s%c%-8.8s %2d", r.id, i == currentRoll ? '*' : ' ', name, r.nextFrame - 1);
    drawRow(row, line, selected);
}

void drawMenu() {
    drawHeader("MENU");
    display.setFont(u8g2_font_6x10_tf);

    int page = menuIndex / MENU_PAGE_SIZE;
    int top = page * MENU_PAGE_SIZE;
    for (int i = top; i < MENU_COUNT && i < top + MENU_PAGE_SIZE; i++) {
        drawRow(i - top, menuItems[i].name, i == menuIndex);
    }
    char pageText[12];
    snprintf(pageText, sizeof(pageText), "%d/%d", page + 1,
             (MENU_COUNT + MENU_PAGE_SIZE - 1) / MENU_PAGE_SIZE);
    display.drawStr(85, 9, pageText);
    drawScrollHints(top > 0, top + MENU_PAGE_SIZE < MENU_COUNT);
    drawControls("BACK", "OK", false);
}

void drawPickRoll() {
    drawHeader("SWITCH ROLL");
    display.drawStr(73, 9, "SHOTS");
    int n = activeCount();
    for (int row = 0; row < SHOT_ROWS && pickTop + row < n; row++)
        drawRollRow(row, nthActive(pickTop + row), pickTop + row == pickIndex);
    if (n == 1) display.drawStr(2, 41, "No others open");
    drawScrollHints(pickTop > 0, pickTop + SHOT_ROWS < n);
    drawControls("BACK", "OK", false);
}

void drawConfirmEnd() {
    drawHeader("END ROLL");
    char line[24];
    snprintf(line, sizeof(line), "End %s?", rolls[currentRoll].id);
    display.drawStr(0, 26, line);

    // What you'll be shooting on afterwards (see endCurrentRoll)
    if (activeCount() == 1) snprintf(line, sizeof(line), "New roll ISO %d", isoValues[isoIndex]);
    else {
        int next = nthActive(0);
        if (next == currentRoll) next = nthActive(1);
        snprintf(line, sizeof(line), "Next roll: %s", rolls[next].id);
    }
    display.drawStr(0, 37, line);

    display.drawStr(0, 50, "OK = YES");
    display.drawStr(0, 61, "BACK = CANCEL");
    drawSideLabels("BACK", "OK");
}

void drawConfirmUndo() {
    drawHeader("UNDO LAST SHOT");
    display.setFont(u8g2_font_6x10_tf);
    const Roll& r = rolls[currentRoll];
    char line[24];
    if (r.nextFrame <= 1) {
        snprintf(line, sizeof(line), "No shots on %s", r.id);
        display.drawStr(0, 26, line);
    } else {
        snprintf(line, sizeof(line), "Delete %s #%02d?", r.id, r.nextFrame - 1);
        display.drawStr(0, 26, undoFailed ? "SD ERROR" : line);
        display.drawStr(0, 38, undoFailed ? "OK = RETRY" : "OK = YES");
    }
    display.drawStr(0, 49, "BACK = CANCEL");
    drawSideLabels("BACK", "OK");
}

void drawNewRoll() {
    drawHeader("NEW ROLL");
    display.setFont(u8g2_font_6x10_tf);
    display.drawStr(0, 26, "FILM ISO");

    char isoText[8];
    sprintf(isoText, "%d", isoValues[isoIndex]);
    display.setFont(u8g2_font_ncenB14_tr);
    display.drawStr(0, 46, isoText);

    drawControls("BACK", "NEXT", false);
}

void drawNickname() {
    drawHeader(editingNick ? "EDIT ROLL NAME" : "ROLL NAME");
    display.setFont(u8g2_font_6x10_tf);
    display.drawStr(0, 34, nickBuf);
    display.drawHLine(nickCursor * 6, 36, 6);        // cursor under the current letter

    display.setFont(u8g2_font_5x7_tf);
    display.drawStr(0, 44, "L/R MOVE  U/D CHANGE");
    display.drawStr(0, 52, !nickIsBlank() ? "OK = SAVE" : editingNick ? "OK = NO NAME" : "OK = SKIP");

    drawControls("BACK", "OK", true);                // all four arrows
}

void drawViewShots() {
    const Roll& r = rolls[reviewRoll];
    char title[NICK_LEN + 1];
    if (r.nick[0]) snprintf(title, sizeof(title), "%s", r.nick);
    else           snprintf(title, sizeof(title), "ROLL %s", r.id + 1);
    drawHeader(title);

    if (shots.empty()) {
        display.drawStr(0, 32, shotsFailed ? "SD ERROR" : "No shots yet");
    } else {
        display.drawVLine(24, 12, 40);   // column separators
        display.drawVLine(58, 12, 40);
        display.setFontMode(1);          // no background behind letters
        for (int i = shotTop; i < (int)shots.size() && i < shotTop + SHOT_ROWS; i++) {
            int y = 23 + (i - shotTop) * 9;
            if (i == shotCursor) {       // selected: black on white
                display.drawBox(0, y - 8, 96, 9);
                display.setDrawColor(0);
                display.drawVLine(24, y - 8, 9);
                display.drawVLine(58, y - 8, 9);
            }
            char num[12];
            snprintf(num, sizeof(num), "#%02d", shots[i].frame);
            display.drawStr(0, y, num);
            display.drawStr(27, y, shots[i].aperture);
            display.drawStr(61, y, shots[i].shutter);
            display.setDrawColor(1);
        }
        display.setFontMode(0);
        drawScrollHints(shotTop > 0, shotTop + SHOT_ROWS < (int)shots.size());
    }
    drawControls(shots.empty() ? "BACK" : "EDIT", "DONE", false);
}

void drawPastRolls() {
    drawHeader("PAST ROLLS");
    int n = pastCount();
    if (n == 0) display.drawStr(0, 32, "No past rolls yet");
    else {
        display.drawStr(73, 9, "SHOTS");
        for (int row = 0; row < SHOT_ROWS && pastTop + row < n; row++)
            drawRollRow(row, nthPast(pastTop + row), pastTop + row == pastCursor);
        drawScrollHints(pastTop > 0, pastTop + SHOT_ROWS < n);
    }
    drawControls("BACK", "OK", false);
}

#define ABOUT_LINES 6
void drawAbout() {
    char lines[ABOUT_LINES][24];
    snprintf(lines[0], 24, "Active Rolls: %d", activeCount());
    snprintf(lines[1], 24, "Done Rolls: %d", pastCount());
    snprintf(lines[2], 24, "Total Shots: %d", totalShots());
    snprintf(lines[3], 24, "Card: %s", sdReady ? "OK" : cardFound ? "CAN'T READ" : "MISSING");
    snprintf(lines[4], 24, "Version: %s", VERSION);
    snprintf(lines[5], 24, "Awesome Cameras");

    drawHeader("ABOUT");
    for (int row = 0; row < SHOT_ROWS && aboutTop + row < ABOUT_LINES; row++)
        drawRow(row, lines[aboutTop + row], false);
    drawScrollHints(aboutTop > 0, aboutTop + SHOT_ROWS < ABOUT_LINES);
    drawControls("BACK", "OK", false);
}

void drawEditShot() {
    drawHeader(editFailed ? "SD ERROR" : "EDIT SHOT");

    char text[28];
    snprintf(text, sizeof(text), "Shot %02d / Roll %s", selectedShot().frame, rolls[reviewRoll].id + 1);
    display.setFont(u8g2_font_6x13B_tf);
    display.drawStr(0, 26, text);

    display.setFont(u8g2_font_5x7_tf);
    display.drawStr(6, 37, "SHTR");
    display.drawStr(44, 37, "APTR");

    display.setFont(u8g2_font_6x10_tf);
    display.drawStr(0, 48, editedShutter());
    display.drawStr(39, 48, editedAperture());
    display.drawHLine(editSetting == 0 ? 0 : 39, 50, 36);

    drawControls("BACK", "SAVE", true);
}

// Shown once at power-on
void drawWelcome() {
    display.clearBuffer();
    for (int x = 6; x < 122; x += 10) {      // film perforations
        display.drawBox(x, 3, 6, 5);
        display.drawBox(x, 56, 6, 5);
    }
    display.setFont(u8g2_font_6x13B_tf);
    display.drawStr(4, 30, "Film Exposure Logger");
    display.setFont(u8g2_font_6x10_tf);
    display.drawStr(7, 46, "By: Awesome Cameras");
    display.sendBuffer();
}

// Bold black-on-white banner for warnings (17 characters max)
void drawBanner(const char* text) {
    display.setFont(u8g2_font_6x13B_tf);
    display.setFontMode(1);
    display.drawBox(0, 0, 106, 17);
    display.setDrawColor(0);
    display.drawStr(2, 13, text);
    display.setDrawColor(1);
    display.setFontMode(0);
}

void drawNoCard() {
    drawBanner(cardFound ? "CAN'T READ CARD" : "NO SD CARD");
    display.drawStr(2, 31, "SHOTS WON'T SAVE");
    display.setFont(u8g2_font_6x10_tf);
    display.drawStr(2, 45, cardFound ? "OK = TRY AGAIN" : "Insert a card");
    display.drawStr(2, 58, cardFound ? "DOWN = FORMAT" : "OK = TRY AGAIN");
    drawSideLabels("SKIP", "OK");
}

void drawFormat() {
    drawBanner("ARE YOU SUUUURE?");
    display.drawStr(2, 29, "ERASES EVERYTHING");
    display.setFont(u8g2_font_6x10_tf);
    display.drawStr(2, 40, "NO FIXER FOR THIS");
    display.drawStr(2, 51, "HOLD OK 3 SEC");
    display.drawFrame(2, 54, 100, 9);
    if (formatHolding) display.drawBox(4, 56, min(formatHeld, (unsigned long)FORMAT_HOLD_MS) * 96 / FORMAT_HOLD_MS, 5);
    drawSideLabels("BACK", "OK");
}

// No room for another roll
void drawRollsFull() {
    drawBanner("99 ROLLS = FULL");
    display.setFont(u8g2_font_6x10_tf);
    display.drawStr(2, 30, "Copy your files");
    display.drawStr(2, 42, "to a computer,");
    display.drawStr(2, 54, "then FORMAT CARD");
    drawSideLabels("BACK", "OK");
}

// Full-screen message with no buttons, shown right away
void showNotice(const char* title, const char* text) {
    display.clearBuffer();
    drawBanner(title);
    display.drawStr(2, 40, text);
    display.sendBuffer();
}

void drawSaveFailed() {
    char line[24];
    snprintf(line, sizeof(line), "SHOT %02d NOT SAVED", rolls[currentRoll].nextFrame);
    drawBanner(line);
    display.drawStr(2, 35, "CHECK SD CARD!");

    display.setFont(u8g2_font_6x10_tf);
    display.drawStr(2, 54, saveFailedJokes[jokeIndex]);

    // OK is the only button that does anything here
    display.drawVLine(106, 0, 64);
    display.setFont(u8g2_font_5x7_tf);
    drawVertical("OK", 114, 48);
}

// ---------- Film Snake ----------

// Just for fun: each film eaten scores one, and every 10 speed it up.
// It never touches the rolls or the SD card, so scores aren't kept.
#define SNAKE_COLS  26
#define SNAKE_ROWS  9
#define SNAKE_START 3       // starting length
#define SNAKE_CELLS (SNAKE_COLS * SNAKE_ROWS)
#define SNAKE_SLOW_MS 260   // time per step at the start
#define SNAKE_FASTER_MS 30  // every 10 films take this much off
#define SNAKE_FAST_MS 80    // top speed
#define SNAKE_BOOST_MS 60   // while holding the arrow it is already moving in
#define SNAKE_HOLD_MS 200   // hold this long to boost, so a tap only turns

enum SnakeState { SNAKE_READY, SNAKE_PLAYING, SNAKE_PAUSED, SNAKE_LOST, SNAKE_WON };
SnakeState snakeState = SNAKE_READY;
struct Cell { int x, y; };
Cell snake[SNAKE_CELLS];    // head first
int snakeLength = SNAKE_START;
Cell snakeFilm;
int snakeDir = 1;           // same numbers as the buttons: 0 left, 1 right, 2 down, 3 up
int snakeTurns[2];          // turns waiting for the next steps, so quick presses aren't lost
int snakeTurnCount = 0;
unsigned long snakeMovedAt = 0;
unsigned long snakePressedAt = 0;   // when an arrow was last pressed

void drawDisplay();

int snakeScore() { return snakeLength - SNAKE_START; }
int snakeStepMs() { return max(SNAKE_SLOW_MS - snakeScore() / 10 * SNAKE_FASTER_MS, SNAKE_FAST_MS); }

// Is the cell on the first n parts of the snake?
bool onSnake(Cell c, int n) {
    for (int i = 0; i < n; i++) if (snake[i].x == c.x && snake[i].y == c.y) return true;
    return false;
}

void placeFilm() {
    do {
        snakeFilm.x = random(SNAKE_COLS);
        snakeFilm.y = random(SNAKE_ROWS);
    } while (onSnake(snakeFilm, snakeLength));
}

void newSnakeGame() {
    snakeLength = SNAKE_START;
    for (int i = 0; i < snakeLength; i++) snake[i] = {8 - i, SNAKE_ROWS / 2};
    snakeDir = 1;
    snakeTurnCount = 0;
    placeFilm();
    snakeState = SNAKE_READY;
}

void stepSnake() {
    if (snakeTurnCount > 0) {
        snakeDir = snakeTurns[0];
        snakeTurns[0] = snakeTurns[1];
        snakeTurnCount--;
    }
    Cell head = snake[0];
    if (snakeDir == 0) head.x--;
    if (snakeDir == 1) head.x++;
    if (snakeDir == 2) head.y++;
    if (snakeDir == 3) head.y--;

    // The tail end moves out of the way, so it can't be hit
    if (head.x < 0 || head.x >= SNAKE_COLS || head.y < 0 || head.y >= SNAKE_ROWS ||
        onSnake(head, snakeLength - 1)) {
        snakeState = SNAKE_LOST;
        return;
    }
    bool ate = head.x == snakeFilm.x && head.y == snakeFilm.y;
    if (ate) snakeLength++;
    for (int i = snakeLength - 1; i > 0; i--) snake[i] = snake[i - 1];
    snake[0] = head;
    if (ate && snakeLength == SNAKE_CELLS) snakeState = SNAKE_WON;   // no room left
    else if (ate) placeFilm();
}

void openFilmSnake() {
    newSnakeGame();
    mode = MODE_SNAKE;
}

void handleSnake(int i) {
    if (i == 4) { mode = MODE_MENU; return; }               // BACK = quit
    bool over = snakeState == SNAKE_LOST || snakeState == SNAKE_WON;
    if (i == 5) {                                           // PLAY / STOP
        if (snakeState == SNAKE_PLAYING) { snakeState = SNAKE_PAUSED; return; }
        if (over) newSnakeGame();
    } else {                                                // arrows steer, and also start
        snakePressedAt = millis();
        if (over) return;
        int last = snakeTurnCount > 0 ? snakeTurns[snakeTurnCount - 1] : snakeDir;
        bool turn = i / 2 != last / 2;                      // not straight on or backwards
        if (turn && snakeTurnCount < 2) snakeTurns[snakeTurnCount++] = i;
    }
    if (snakeState != SNAKE_PLAYING) {
        snakeState = SNAKE_PLAYING;
        snakeMovedAt = millis();
    }
}

// Called from every loop(): move the snake when its next step is due
void updateSnake(unsigned long now) {
    if (mode != MODE_SNAKE || snakeState != SNAKE_PLAYING) return;
    bool boost = lastStates[snakeDir] == LOW && now - snakePressedAt >= SNAKE_HOLD_MS;
    if (now - snakeMovedAt < (unsigned long)(boost ? SNAKE_BOOST_MS : snakeStepMs())) return;
    snakeMovedAt = now;
    stepSnake();
    drawDisplay();
}

// Message box over the game (14 characters max)
void drawSnakeMessage(const char* title, const char* text) {
    display.setDrawColor(0);
    display.drawBox(8, 18, 91, 27);
    display.setDrawColor(1);
    display.drawFrame(8, 18, 91, 27);
    display.setFont(u8g2_font_6x13B_tf);
    display.drawStr(53 - (int)strlen(title) * 3, 30, title);
    display.setFont(u8g2_font_6x10_tf);
    display.drawStr(53 - (int)strlen(text) * 3, 41, text);
}

void drawSnake() {
    drawHeader("FILM SNAKE");
    char score[12];
    snprintf(score, sizeof(score), "%3d", snakeScore());
    display.drawStr(87, 9, score);

    // Walls: the header's rule, these two lines and the side labels' divider
    display.drawVLine(0, 12, 39);
    display.drawHLine(0, 50, 106);

    for (int i = 0; i < snakeLength; i++)
        display.drawBox(2 + snake[i].x * 4, 14 + snake[i].y * 4, 3, 3);
    if (snakeState != SNAKE_WON) {                          // a little film canister
        int x = 2 + snakeFilm.x * 4, y = 14 + snakeFilm.y * 4;
        display.drawFrame(x - 1, y, 5, 4);
        display.drawPixel(x + 1, y - 1);
    }

    if (snakeState == SNAKE_READY)  drawSnakeMessage("EAT THE FILM", "10 = SPEED UP");
    if (snakeState == SNAKE_PAUSED) drawSnakeMessage("PAUSED", "PLAY = GO ON");
    if (snakeState == SNAKE_LOST)   drawSnakeMessage("LIGHT LEAK!", "GAME OVER");
    if (snakeState == SNAKE_WON)    drawSnakeMessage("NO ROOM LEFT!", "YOU WIN");
    drawControls("BACK", snakeState == SNAKE_PLAYING ? "STOP" : "PLAY", true);
}

void drawDisplay() {
    display.clearBuffer();
    switch (mode) {
        case MODE_MAIN:        drawMain(); break;
        case MODE_MENU:        drawMenu(); break;
        case MODE_PICK_ROLL:   drawPickRoll(); break;
        case MODE_CONFIRM_END: drawConfirmEnd(); break;
        case MODE_CONFIRM_UNDO: drawConfirmUndo(); break;
        case MODE_NEW_ROLL:    drawNewRoll(); break;
        case MODE_NICKNAME:    drawNickname(); break;
        case MODE_VIEW_SHOTS:  drawViewShots(); break;
        case MODE_EDIT_SHOT:   drawEditShot(); break;
        case MODE_SAVE_FAILED: drawSaveFailed(); break;
        case MODE_NO_CARD:     drawNoCard(); break;
        case MODE_FORMAT:      drawFormat(); break;
        case MODE_PAST_ROLLS:  drawPastRolls(); break;
        case MODE_SNAKE:       drawSnake(); break;
        case MODE_ABOUT:       drawAbout(); break;
        case MODE_ROLLS_FULL:  drawRollsFull(); break;
    }
    display.sendBuffer();
}



// ---------- Input ----------

void changeSetting(int direction) {
    if (selectedSetting == 0) shutterIndex  = constrain(shutterIndex + direction, 0, (int)COUNT(shutters) - 1);
    if (selectedSetting == 1) apertureIndex = constrain(apertureIndex + direction, 0, (int)COUNT(apertures) - 1);
}

void handleMain(int i) {
    if (i == 0 || i == 1) selectedSetting = (selectedSetting == 0) ? 1 : 0;   // toggle shutter/aperture
    if (i == 2) changeSetting(-1);
    if (i == 3) changeSetting(1);
    if (i == 4) { mode = MODE_MENU; menuIndex = 0; }   // MENU
    if (i == 5) {                                      // SHOT
        if (rollFull(currentRoll)) {                   // the screen already says FULL
            Serial.println("ROLL FULL");
            return;
        }
        shotTime = millis();
        bool ok = logFrame();
        if (!ok && remountCard()) {                    // the card may have been reseated
            if (rollFull(currentRoll)) return;         // remounting can switch to a full roll
            ok = logFrame();
        }
        Serial.println(ok ? "FRAME LOGGED" : "LOG FAILED");
        if (ok) rolls[currentRoll].nextFrame++;
        else {
            jokeIndex = random(COUNT(saveFailedJokes));
            mode = MODE_SAVE_FAILED;
        }
    }
}

// Show a roll's shots, starting on the latest
void openReview(int roll) {
    reviewRoll = roll;
    loadShots();
    shotTop = 0;
    selectShot((int)shots.size() - 1);
    mode = MODE_VIEW_SHOTS;
}

void openFormat(Mode from) {
    formatReturn = from;
    formatHolding = false;
    mode = MODE_FORMAT;
}

// ---- Menu actions (see menuItems) ----

void openSwitchRoll() {
    pickIndex = 0;
    for (int n = 0; n < activeCount(); n++)
        if (nthActive(n) == currentRoll) pickIndex = n;
    pickTop = 0;
    keepVisible(pickIndex, pickTop);
    mode = MODE_PICK_ROLL;
}

void openNewRoll() {
    if (rollListFull()) { mode = MODE_ROLLS_FULL; return; }
    initNickEntry();
    editingNick = false;
    mode = MODE_NEW_ROLL;
}

void openEditName() {
    initNickEntry(rolls[currentRoll].nick);
    editingNick = true;
    mode = MODE_NICKNAME;
}

void openEndRoll() {
    // Ending the only open roll starts a new one, so there has to be room for it
    mode = (rollListFull() && activeCount() == 1) ? MODE_ROLLS_FULL : MODE_CONFIRM_END;
}

void openReviewRoll() { openReview(currentRoll); }

void openPastRolls() {
    pastCursor = pastTop = 0;
    mode = MODE_PAST_ROLLS;
}

void openUndo() {
    undoFailed = false;
    mode = MODE_CONFIRM_UNDO;
}

void openFormatCard() { openFormat(MODE_MENU); }

void openAbout() {
    // Check the card now: it may have been taken out or put back
    if (!(sdReady && SD.exists(LOG_FILE)) && !remountCard()) cardFound = cardAnswers();
    aboutTop = 0;
    mode = MODE_ABOUT;
}

void handleAbout(int i) {
    if (i == 2) aboutTop = SHOT_ROWS;   // down: second page
    if (i == 3) aboutTop = 0;           // up: first page
    if (i == 4 || i == 5) mode = MODE_MENU;
}

void handleMenu(int i) {
    if (i == 4) mode = MODE_MAIN;                                       // BACK
    if (i == 2) menuIndex = min(menuIndex + 1, MENU_COUNT - 1);         // down, stops at the end
    if (i == 3) menuIndex = max(menuIndex - 1, 0);                      // up, stops at the top
    if (i == 5) menuItems[menuIndex].open();                            // OK
}

void handlePickRoll(int i) {
    int n = activeCount();
    if (i == 4) mode = MODE_MENU;                       // BACK
    if (i == 2) pickIndex = min(pickIndex + 1, n - 1);  // down
    if (i == 3) pickIndex = max(pickIndex - 1, 0);      // up
    keepVisible(pickIndex, pickTop);
    if (i == 5) {                                       // OK
        currentRoll = nthActive(pickIndex);
        mode = MODE_MAIN;
    }
}

void handleConfirmEnd(int i) {
    if (i == 4) mode = MODE_MENU;                       // BACK = cancel
    if (i == 5) {                                       // OK = end the roll
        endCurrentRoll();
        mode = MODE_MAIN;
    }
}

void handleConfirmUndo(int i) {
    if (i == 4) mode = MODE_MENU;                       // BACK = cancel
    if (i == 5) {                                       // OK = delete the shot
        if (rolls[currentRoll].nextFrame <= 1) {        // nothing to undo
            mode = MODE_MENU;
            return;
        }
        undoFailed = !undoLastShot();
        Serial.println(undoFailed ? "UNDO FAILED" : "SHOT UNDONE");
        if (!undoFailed) mode = MODE_MAIN;
    }
}

void handleNewRoll(int i) {
    if (i == 4) mode = MODE_MENU;                                       // BACK = cancel
    if (i == 2) isoIndex = constrain(isoIndex - 1, 0, (int)COUNT(isoValues) - 1);  // down
    if (i == 3) isoIndex = constrain(isoIndex + 1, 0, (int)COUNT(isoValues) - 1);  // up
    if (i == 5) mode = MODE_NICKNAME;           // OK = next   
}

void handleNickname(int i) {
    if (i == 0) nickCursor = constrain(nickCursor - 1, 0, NICK_LEN - 1);   // left
    if (i == 1) nickCursor = constrain(nickCursor + 1, 0, NICK_LEN - 1);   // right
    if (i == 2 || i == 3) {                                                 // down / up
        const char* p = strchr(NICK_CHARS, nickBuf[nickCursor]);
        int idx = p ? (int)(p - NICK_CHARS) : 0;
        idx = (idx + (i == 3 ? 1 : NICK_CHARS_COUNT - 1)) % NICK_CHARS_COUNT;
        nickBuf[nickCursor] = NICK_CHARS[idx];
    }
    if (i == 4) mode = editingNick ? MODE_MENU : MODE_NEW_ROLL;             // BACK to menu / ISO
    if (i == 5) {                                                           // OK = save / create
        char nick[NICK_LEN + 1];
        getTrimmedNick(nick);
        if (editingNick) renameCurrentRoll(nick);
        else createRoll(isoValues[isoIndex], nick);
        mode = MODE_MAIN;
    }
}

void handlePastRolls(int i) {
    int n = pastCount();
    if (i == 4 || n == 0) {
        if (i == 4 || i == 5) mode = MODE_MENU;
        return;
    }
    if (i == 2) pastCursor = min(pastCursor + 1, n - 1);    // down = older
    if (i == 3) pastCursor = max(pastCursor - 1, 0);        // up = newer
    keepVisible(pastCursor, pastTop);
    if (i == 5) openReview(nthPast(pastCursor));
}

void handleViewShots(int i) {
    bool past = reviewRoll != currentRoll;       // opened from PAST ROLLS
    if (i == 2) selectShot(shotCursor + 1);      // down = newer
    if (i == 3) selectShot(shotCursor - 1);      // up = older
    if (i == 4) {
        if (shots.empty()) mode = past ? MODE_PAST_ROLLS : MODE_MENU;   // BACK
        else {                                   // EDIT the selected shot
            startShotEdit();
            mode = MODE_EDIT_SHOT;
        }
    }
    if (i == 5) mode = past ? MODE_PAST_ROLLS : MODE_MAIN;              // DONE
}

void handleEditShot(int i) {
    if (i == 0 || i == 1) editSetting = (editSetting == 0) ? 1 : 0;
    if (i == 2 || i == 3) {
        int d = (i == 3) ? 1 : -1;
        if (editSetting == 0) editShutter  = constrain(editShutter + d, 0, (int)COUNT(shutters) - 1);
        else                  editAperture = constrain(editAperture + d, 0, (int)COUNT(apertures) - 1);
    }
    if (i == 4) mode = MODE_VIEW_SHOTS;                     // BACK = cancel
    if (i == 5) {                                           // SAVE
        editFailed = !saveShotEdit();
        Serial.println(editFailed ? "EDIT FAILED" : "SHOT SAVED");
        if (!editFailed) {
            loadShots();
            selectShot(shotCursor);
            mode = MODE_VIEW_SHOTS;
        }
    }
}

// Power-on warning when the card is missing or can't be read
void handleNoCard(int i) {
    if (i == 4) mode = MODE_MAIN;       // SKIP: carry on without a card
    if (i == 2 && cardFound) openFormat(MODE_NO_CARD);   // DOWN: format an unreadable card
    if (i == 5) {                       // OK: try again
        if (remountCard()) {
            useLastSettings();
            mode = MODE_MAIN;
        } else {
            cardFound = cardAnswers();
        }
    }
}

void handleFormat(int i) {
    if (i == 4) {                       // BACK = cancel
        formatHolding = false;
        mode = formatReturn;
    }
    if (i == 5) {                       // OK: start filling the bar
        formatHolding = true;
        formatHoldStart = millis();
        formatHeld = 0;
    }
}

void runFormat() {
    showNotice("FORMATTING...", "DON'T POWER OFF");
    bool ok = formatCard();
    cardLoaded = false;                 // forget the old rolls, whatever is on the card now
    if (ok && remountCard()) {
        showNotice("CARD FORMATTED", "READY TO SHOOT");
        delay(1500);
        mode = MODE_MAIN;
    } else {
        cardFound = cardAnswers();
        mode = MODE_NO_CARD;
    }
}

// Called from every loop(): format once OK has been held long enough
void updateFormatHold(unsigned long now) {
    if (mode != MODE_FORMAT || !formatHolding) return;
    formatHeld = now - formatHoldStart;
    if (lastStates[5] == HIGH) formatHolding = false;       // let go: cancel
    else if (formatHeld >= FORMAT_HOLD_MS) {
        formatHolding = false;
        runFormat();
    }
    drawDisplay();
}

void handleSaveFailed(int i) {
    if (i == 5) mode = MODE_MAIN;       // OK: same frame, nothing was logged
}

void handleButton(int i) {
    switch (mode) {
        case MODE_MAIN:        handleMain(i); break;
        case MODE_MENU:        handleMenu(i); break;
        case MODE_PICK_ROLL:   handlePickRoll(i); break;
        case MODE_CONFIRM_END: handleConfirmEnd(i); break;
        case MODE_CONFIRM_UNDO: handleConfirmUndo(i); break;
        case MODE_NEW_ROLL:    handleNewRoll(i); break;
        case MODE_NICKNAME: handleNickname(i); break;
        case MODE_VIEW_SHOTS:  handleViewShots(i); break;
        case MODE_EDIT_SHOT:   handleEditShot(i); break;
        case MODE_SAVE_FAILED: handleSaveFailed(i); break;
        case MODE_NO_CARD:     handleNoCard(i); break;
        case MODE_FORMAT:      handleFormat(i); break;
        case MODE_PAST_ROLLS:  handlePastRolls(i); break;
        case MODE_SNAKE:       handleSnake(i); break;
        case MODE_ABOUT:       handleAbout(i); break;
        case MODE_ROLLS_FULL:  if (i == 4 || i == 5) mode = MODE_MENU; break;
    }
}


// Debounced state of button i, given its latest pin reading
bool debounce(int i, bool raw, unsigned long now) {
    if (raw != rawStates[i]) {
        rawStates[i] = raw;
        rawChangedAt[i] = now;
    }
    return (now - rawChangedAt[i] >= DEBOUNCE_MS) ? raw : lastStates[i];
}

// ---------- Screen sleep ----------

void setScreen(ScreenState s) {
    if (s == screenState) return;
    if (s != SCREEN_OFF) display.setContrast(s == SCREEN_DIM ? CONTRAST_DIM : CONTRAST_NORMAL);
    display.setPowerSave(s == SCREEN_OFF ? 1 : 0);
    screenState = s;
}

// Called from every loop(): dim, then turn off, once no button has been down for a while
void updateScreen() {
    for (int i = 0; i < 6; i++) if (lastStates[i] == LOW) lastActivity = millis();
    unsigned long idle = millis() - lastActivity;
    setScreen(idle >= OFF_AFTER_MS ? SCREEN_OFF : idle >= DIM_AFTER_MS ? SCREEN_DIM : SCREEN_ON);
}

// ---------- Arduino ----------

void setup() {
    Serial.begin(115200);

    pinMode(BUTTON_1, INPUT_PULLUP);
    pinMode(BUTTON_2, INPUT_PULLUP);
    pinMode(BUTTON_3, INPUT_PULLUP);
    pinMode(BUTTON_4, INPUT_PULLUP);
    pinMode(BUTTON_5, INPUT_PULLUP);
    pinMode(BUTTON_6, INPUT_PULLUP);

    Wire.begin(OLED_SDA, OLED_SCL);
    display.setI2CAddress(0x3C * 2);
    display.begin();

    display.setBusClock(400000);

    drawWelcome();
    unsigned long welcomeAt = millis();

    sdReady = initSD();
    cardFound = sdReady || cardAnswers();
    Serial.println(sdReady ? "SD OK" : cardFound ? "SD CARD UNREADABLE" : "NO SD CARD");
    if (sdReady) loadRolls();
    ensureRoll();

    useLastSettings();
    if (!sdReady) mode = MODE_NO_CARD;

    // The card was read behind the welcome screen; wait out what's left of its time
    while (millis() - welcomeAt < WELCOME_MS) delay(10);
    drawDisplay();
    lastActivity = millis();
    Serial.println("FILM EXPOSURE LOGGER READY");
}

void loop() {
    int pins[] = {BUTTON_1, BUTTON_2, BUTTON_3, BUTTON_4, BUTTON_5, BUTTON_6};

    for (int i = 0; i < 6; i++) {
        unsigned long now = millis();   // read per button: handling one can take a while
        bool currentState = debounce(i, digitalRead(pins[i]), now);

        if (currentState == HIGH) wakePress[i] = false;

        if (currentState == LOW && lastStates[i] == HIGH && screenState == SCREEN_OFF) {
            // This press only wakes the screen
            wakePress[i] = true;
            setScreen(SCREEN_ON);
        } else if (wakePress[i]) {
            // Still holding the button that woke the screen
        } else if (currentState == LOW && lastStates[i] == HIGH) {
            // New press
            handleButton(i);
            drawDisplay();
            repeatCount[i] = 0;
            nextRepeatAt[i] = now + REPEAT_DELAY_MS;
        } else if (currentState == LOW && isRepeatable(i) &&
                   (long)(now - nextRepeatAt[i]) >= 0) {
            // Held down: repeat
            handleButton(i);
            drawDisplay();
            repeatCount[i]++;
            nextRepeatAt[i] = now + (repeatCount[i] >= REPEAT_ACCEL_AFTER
                                     ? REPEAT_FAST_MS : REPEAT_SLOW_MS);
        }

        lastStates[i] = currentState;
    }

    updateFormatHold(millis());
    updateSnake(millis());
    updateScreen();
    delay(5);
}