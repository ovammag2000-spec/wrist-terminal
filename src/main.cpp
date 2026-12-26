#include <Arduino.h>
#include <U8g2lib.h>

U8G2_SH1106_128X64_NONAME_F_4W_SW_SPI u8g2(U8G2_R0, 12, 11, 13, 9, 10);

const int PIN_GRP1 = 4; // А-Й | JOY: Влево
const int PIN_GRP2 = 5; // К-У | JOY: Вправо
const int PIN_GRP3 = 6; // Ф-Я | JOY: Вверх
const int PIN_ACT  = 7; // Клик: пробел | Удержание 2с: [DEL] / [SPC] | JOY: Вниз
const int PIN_MODE = 0; // Встроенная BOOT: переключение TEXT / JOY

enum Mode { MODE_TEXT, MODE_GAMEPAD };
Mode currentMode = MODE_TEXT;

const char* RU_G1[] = {"А","Б","В","Г","Д","Е","Ё","Ж","З","И","Й"};
const char* RU_G2[] = {"К","Л","М","Н","О","П","Р","С","Т","У"," "};
const char* RU_G3[] = {"Ф","Х","Ц","Ч","Ш","Щ","Ъ","Ы","Ь","Э","Ю","Я"};

String textBuf = "";

int activeGrp = -1;
int activeIdx = 0;
unsigned long grpStart = 0;
unsigned long grpStep = 0;

bool actHeld = false;
unsigned long actStart = 0;
bool actMenu = false;
bool actDel = true;
unsigned long actToggle = 0;
bool actIgnoreRelease = false;

bool lastModeState = HIGH;
unsigned long lastModeMs = 0;

int joyX = 64;
int joyY = 38;

void addText(const char* s) {
  if (textBuf.length() > 36) textBuf.remove(0, 1);
  textBuf += s;
}

void delLastChar() {
  if (textBuf.length() == 0) return;
  int len = textBuf.length();
  int cut = 1;
  while (len - cut > 0 && ((uint8_t)textBuf[len - cut] & 0xC0) == 0x80) {
    cut++;
  }
  textBuf.remove(len - cut);
}

void stepGroup(int pin, int grp, const char** arr, int count) {
  bool pressed = (digitalRead(pin) == LOW);
  unsigned long now = millis();

  if (pressed && activeGrp == -1) {
    activeGrp = grp;
    activeIdx = 0;
    grpStart = now;
    grpStep = now;
  } else if (pressed && activeGrp == grp) {
    if (now - grpStart >= 600 && now - grpStep >= 650) {
      activeIdx = (activeIdx + 1) % count;
      grpStep = now;
    }
  } else if (!pressed && activeGrp == grp) {
    addText(arr[activeIdx]);
    activeGrp = -1;
  }
}

void stepAct() {
  bool pressed = (digitalRead(PIN_ACT) == LOW);
  unsigned long now = millis();

  if (pressed && !actHeld) {
    actHeld = true;
    actStart = now;
    actMenu = false;
    actDel = true;
    actIgnoreRelease = false;
  } else if (pressed && actHeld) {
    unsigned long held = now - actStart;
    if (held >= 2000) {
      if (!actMenu) {
        actMenu = true;
        actToggle = now;
      } else if (now - actToggle >= 900) {
        actDel = !actDel;
        actToggle = now;
      }
    }
    if (held >= 3200 && !actIgnoreRelease) {
      currentMode = (currentMode == MODE_TEXT) ? MODE_GAMEPAD : MODE_TEXT;
      actIgnoreRelease = true;
      actMenu = false;
    }
  } else if (!pressed && actHeld) {
    if (!actIgnoreRelease) {
      if (actMenu) {
        if (actDel) delLastChar();
        else addText(" ");
      } else if (now - actStart < 550) {
        addText(" ");
      }
    }
    actHeld = false;
    actMenu = false;
    actIgnoreRelease = false;
  }
}

void drawScreen() {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x13_t_cyrillic);

  u8g2.setCursor(0, 12);
  u8g2.print(currentMode == MODE_TEXT ? "MODE: TEXT" : "MODE: JOY");

  if (currentMode == MODE_TEXT) {
    u8g2.setCursor(0, 30);
    u8g2.print(textBuf);

    u8g2.setCursor(0, 58);
    if (actMenu) {
      u8g2.print(actDel ? "[DEL]  SPC" : "DEL  [SPC]");
    } else if (activeGrp == 0) {
      u8g2.printf("А-Й: %s", RU_G1[activeIdx]);
    } else if (activeGrp == 1) {
      u8g2.printf("К-У: %s", RU_G2[activeIdx]);
    } else if (activeGrp == 2) {
      u8g2.printf("Ф-Я: %s", RU_G3[activeIdx]);
    } else {
      u8g2.print("4:SPC 2s:DEL/SPC");
    }
  } else {
    u8g2.drawFrame(0, 16, 128, 47);
    u8g2.drawDisc(joyX, joyY, 4);
  }

  u8g2.sendBuffer();
}

void setup() {
  u8g2.begin();
  u8g2.enableUTF8Print();

  pinMode(PIN_GRP1, INPUT_PULLUP);
  pinMode(PIN_GRP2, INPUT_PULLUP);
  pinMode(PIN_GRP3, INPUT_PULLUP);
  pinMode(PIN_ACT,  INPUT_PULLUP);
  pinMode(PIN_MODE, INPUT_PULLUP);
}

void loop() {
  unsigned long now = millis();
  bool modeNow = digitalRead(PIN_MODE);
  if (lastModeState == HIGH && modeNow == LOW && (now - lastModeMs > 250)) {
    currentMode = (currentMode == MODE_TEXT) ? MODE_GAMEPAD : MODE_TEXT;
    lastModeMs = now;
  }
  lastModeState = modeNow;

  if (currentMode == MODE_TEXT) {
    stepGroup(PIN_GRP1, 0, RU_G1, 11);
    stepGroup(PIN_GRP2, 1, RU_G2, 11);
    stepGroup(PIN_GRP3, 2, RU_G3, 12);
    stepAct();
  } else {
    if (digitalRead(PIN_GRP1) == LOW) joyX = max(6, joyX - 2);
    if (digitalRead(PIN_GRP2) == LOW) joyX = min(122, joyX + 2);
    if (digitalRead(PIN_GRP3) == LOW) joyY = max(22, joyY - 2);
    if (digitalRead(PIN_ACT)  == LOW) joyY = min(57, joyY + 2);
  }

  drawScreen();
  delay(20);
}
