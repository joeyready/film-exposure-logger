#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>
#include <SPI.h>
#include <SD.h>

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
const char* LOG_TMP    = "/exposures.tmp";   // used while undoing a shot
const char* LOG_BAK    = "/exposures.bak";
bool sdReady = false;

// Buttons
#define BUTTON_1 13  // left
#define BUTTON_2 14  // right
#define BUTTON_3 25  // down (-1)
#define BUTTON_4 26  // up (+1)
#define BUTTON_5 27  // MENU (main) / BACK (menus)
#define BUTTON_6 32  // SHOT (main) / OK (menus)

// Exposure settings
int selectedSetting = 0;   // 0 = shutter, 1 = aperture (ISO is set per roll)

const char* shutters[]  = {"30s", "15s", "8s", "4s", "2s", "1s", "1/2", "1/4", "1/8", "1/15", "1/30", "1/60", "1/125", "1/250", "1/500", "1/1000", "1/2000", "1/4000", "1/8000"};
const char* apertures[] = {"f/1", "f/1.2", "f/1.4", "f/1.8", "f/2", "f/2.8", "f/4", "f/5.6", "f/8", "f/11", "f/16", "f/22", "f/32"};
const int   isoValues[] = {50, 100, 200, 400, 800, 1600, 3200};
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define DEFAULT_ISO 400

int shutterIndex = 12;   // 1/125
int apertureIndex = 7;   // f/5.6
int isoIndex = 2;        // ISO choice in the NEW ROLL screen (400)

bool lastStates[6] = {HIGH, HIGH, HIGH, HIGH, HIGH, HIGH};

// Rolls
#define MAX_ROLLS 48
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
enum Mode { MODE_MAIN, MODE_MENU, MODE_PICK_ROLL, MODE_CONFIRM_END, MODE_CONFIRM_UNDO, MODE_NEW_ROLL, MODE_NICKNAME };
Mode mode = MODE_MAIN;

// Roll nickname entry (no commas, so the CSV can't break)
const char NICK_CHARS[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-+./";
#define NICK_CHARS_COUNT ((int)sizeof(NICK_CHARS) - 1)
char nickBuf[NICK_LEN + 1];
int nickCursor = 0;

void initNickEntry() {
    memset(nickBuf, ' ', NICK_LEN);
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
    return mode == MODE_MAIN || mode == MODE_NEW_ROLL || mode == MODE_NICKNAME;
}

const char* menuItems[] = {"SWITCH ROLL", "NEW ROLL", "END ROLL", "UNDO LAST SHOT"};
const int MENU_COUNT = 4;
int menuIndex = 0;
int pickIndex = 0;
bool undoFailed = false;   // shows an error on the undo screen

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

// iso > 0 is written as a third column, a non-empty nick as a fourth
bool appendRollEvent(const char* id, const char* event, int iso = 0, const char* nick = "") {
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

    // Power was lost in the middle of an undo: put the original log back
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
            } else if (ev == "ended" && idx >= 0) {
                rolls[idx].active = false;
            }
        }
        f.close();
    }

    f = SD.open(LOG_FILE, FILE_READ);
    if (f) {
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
        }
        f.close();
    }

    // Resume the roll you last shot, if it's still open
    int idx = findRoll(lastId);
    if (idx >= 0 && rolls[idx].active) currentRoll = idx;
}

void ensureRoll() {
    if (currentRoll < 0 || !rolls[currentRoll].active) currentRoll = nthActive(0);
    if (currentRoll < 0) createRoll(isoValues[isoIndex]);
}

bool logFrame() {
    if (!sdReady || currentRoll < 0) return false;

    File f = SD.open(LOG_FILE, FILE_APPEND);
    if (!f) return false;

    f.printf("%s,%d,%s,%s,%d,%lu\n",
             rolls[currentRoll].id,
             rolls[currentRoll].nextFrame,
             shutters[shutterIndex],
             apertures[apertureIndex],
             rolls[currentRoll].iso,
             millis());
    f.close();
    return true;
}

// Copy the log to LOG_TMP, leaving out the bytes in [cutStart, cutEnd)
bool copyLogWithout(size_t cutStart, size_t cutEnd) {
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
            ok = in.seek(pos);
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
    ok = check.size() == size - (cutEnd - cutStart);
    check.close();
    return ok;
}

// Remove the last row for this roll and frame. True if the row is gone,
// including when it was never saved in the first place.
bool deleteLoggedFrame(const char* id, int frame) {
    File f = SD.open(LOG_FILE, FILE_READ);
    if (!f) return false;

    char prefix[24];
    snprintf(prefix, sizeof(prefix), "%s,%d,", id, frame);
    bool found = false;
    size_t cutStart = 0, cutEnd = 0;
    while (f.available()) {
        size_t start = f.position();
        String line = f.readStringUntil('\n');
        if (line.startsWith(prefix)) {
            found = true;
            cutStart = start;
            cutEnd = f.position();
        }
    }
    bool readAll = f.position() == f.size();
    f.close();
    if (!readAll) return false;
    if (!found) return true;

    if (!copyLogWithout(cutStart, cutEnd)) return false;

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
    // Without a card nothing was saved, so only the counter needs undoing
    if (sdReady && !deleteLoggedFrame(r.id, r.nextFrame - 1)) return false;
    r.nextFrame--;
    return true;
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

// top/bottom = labels for buttons 5 and 6
// allArrows = true on the main screen (4 arrows), false in menus (up/down only)
void drawControls(const char* top, const char* bottom, bool allArrows) {
    if (allArrows) {
        drawArrow('L', 13);
        drawArrow('R', 39);
    }
    drawArrow('D', 65);
    drawArrow('U', 91);

    // Right column: full-height divider, separator, labels
    display.drawVLine(106, 0, 64);
    display.drawHLine(106, 32, 22);
    display.setFont(u8g2_font_5x7_tf);
    drawVertical(top, 114, 9);

    // Two-letter labels (OK) sit one letter lower than four-letter ones (SHOT)
    int bottomY = (strlen(bottom) == 2) ? 48 : 41;
    drawVertical(bottom, 114, bottomY);
}

void drawMain() {
    drawHeader(rolls[currentRoll].nick[0] ? rolls[currentRoll].nick : "FILM LOGGER");

    char frameText[28];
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

void drawMenu() {
    drawHeader("MENU");
    display.setFont(u8g2_font_6x10_tf);
    for (int i = 0; i < MENU_COUNT; i++) {
        int y = 23 + i * 9;
        if (i == menuIndex) display.drawStr(0, y, ">");
        display.drawStr(10, y, menuItems[i]);
    }
    drawControls("BACK", "OK", false);
}

void drawPickRoll() {
    drawHeader("SWITCH ROLL");
    display.setFont(u8g2_font_6x10_tf);
    int n = activeCount();
    int top = pickIndex > 3 ? pickIndex - 3 : 0;
    for (int row = 0; row < 4 && top + row < n; row++) {
        int i = nthActive(top + row);
        int y = 23 + row * 9;
        char line[24];
        if (rolls[i].nick[0])
            snprintf(line, sizeof(line), "%s %.9s%s", rolls[i].id, rolls[i].nick,
                    i == currentRoll ? " *" : "");
        else
            sprintf(line, "%s %d FR%03d%s", rolls[i].id, rolls[i].iso, rolls[i].nextFrame,
                    i == currentRoll ? " *" : "");
        if (top + row == pickIndex) display.drawStr(0, y, ">");
        display.drawStr(10, y, line);
    }
    drawControls("BACK", "OK", false);
}

void drawConfirmEnd() {
    drawHeader("END ROLL");
    display.setFont(u8g2_font_6x10_tf);
    char line[24];
    sprintf(line, "End %s?", rolls[currentRoll].id);
    display.drawStr(0, 32, line);
    display.drawStr(0, 46, "OK = YES");
    display.drawStr(0, 56, "BACK = CANCEL");
    drawControls("BACK", "OK", false);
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
    drawControls("BACK", "OK", false);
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
    drawHeader("ROLL NAME");
    display.setFont(u8g2_font_6x10_tf);
    display.drawStr(0, 34, nickBuf);
    display.drawHLine(nickCursor * 6, 36, 6);        // cursor under the current letter

    display.setFont(u8g2_font_5x7_tf);
    display.drawStr(0, 44, "L/R MOVE  U/D CHANGE");
    display.drawStr(0, 52, nickIsBlank() ? "OK = SKIP" : "OK = SAVE");

    drawControls("BACK", "OK", true);                // all four arrows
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
        bool ok = logFrame();
        Serial.println(ok ? "FRAME LOGGED" : "LOG FAILED");
        rolls[currentRoll].nextFrame++;
    }
}

void handleMenu(int i) {
    if (i == 4) mode = MODE_MAIN;                                       // BACK
    if (i == 2) menuIndex = (menuIndex + 1) % MENU_COUNT;               // down
    if (i == 3) menuIndex = (menuIndex + MENU_COUNT - 1) % MENU_COUNT;  // up
    if (i == 5) {                                                       // OK
        if (menuIndex == 0) {                       // SWITCH ROLL
            mode = MODE_PICK_ROLL;
            pickIndex = 0;
            for (int n = 0; n < activeCount(); n++)
                if (nthActive(n) == currentRoll) pickIndex = n;
        }       else if (menuIndex == 1) {                // NEW ROLL
                    initNickEntry();
                    mode = MODE_NEW_ROLL; 
        }
        else if (menuIndex == 2) {                  // END ROLL
            mode = MODE_CONFIRM_END;
        }
        else {                                      // UNDO LAST SHOT
            undoFailed = false;
            mode = MODE_CONFIRM_UNDO;
        }
    }
}

void handlePickRoll(int i) {
    int n = activeCount();
    if (i == 4) mode = MODE_MENU;                       // BACK
    if (i == 2) pickIndex = (pickIndex + 1) % n;        // down
    if (i == 3) pickIndex = (pickIndex + n - 1) % n;    // up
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
    if (i == 4) mode = MODE_NEW_ROLL;                                       // BACK to ISO
    if (i == 5) {                                                           // OK = create
        char nick[NICK_LEN + 1];
        getTrimmedNick(nick);
        createRoll(isoValues[isoIndex], nick);
        mode = MODE_MAIN;
    }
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
    }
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

    sdReady = initSD();
    Serial.println(sdReady ? "SD OK" : "SD FAILED");
    if (sdReady) loadRolls();
    ensureRoll();

    drawDisplay();
    Serial.println("FILM EXPOSURE LOGGER READY");
}

void loop() {
    int pins[] = {BUTTON_1, BUTTON_2, BUTTON_3, BUTTON_4, BUTTON_5, BUTTON_6};
    unsigned long now = millis();

    for (int i = 0; i < 6; i++) {
        bool currentState = digitalRead(pins[i]);

        if (currentState == LOW && lastStates[i] == HIGH) {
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

    delay(20);
}