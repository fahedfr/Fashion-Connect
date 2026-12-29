// Pin definitions matching your exact breadboard wiring
const int BUTTON_PIN = 2;
const int SEG_PINS[7] = {3, 4, 5, 6, 7, 8, 9}; // A, B, C, D, E, F, G
const int DIGIT1_PIN = 10; // Left 5161BS (Transistor 1)
const int DIGIT2_PIN = 11; // Right 5161BS (Transistor 2)
const int LED_PIN    = 13; // Red status LED

// 5161BS is Common Anode and 2N3906 is PNP, so both are active LOW
const int SEG_ON    = LOW;
const int SEG_OFF   = HIGH;
const int DIGIT_ON  = LOW;
const int DIGIT_OFF = HIGH;

// Segment patterns for 0-9 and '-' (index 10): {A, B, C, D, E, F, G}
const byte DIGITS[11][7] = {
  {1, 1, 1, 1, 1, 1, 0}, // 0
  {0, 1, 1, 0, 0, 0, 0}, // 1
  {1, 1, 0, 1, 1, 0, 1}, // 2
  {1, 1, 1, 1, 0, 0, 1}, // 3
  {0, 1, 1, 0, 0, 1, 1}, // 4
  {1, 0, 1, 1, 0, 1, 1}, // 5
  {1, 0, 1, 1, 1, 1, 1}, // 6
  {1, 1, 1, 0, 0, 0, 0}, // 7
  {1, 1, 1, 1, 1, 1, 1}, // 8
  {1, 1, 1, 1, 0, 1, 1}, // 9
  {0, 0, 0, 0, 0, 0, 1}  // 10 = '-'
};

// Timer & button state
bool isRunning = false;
bool hasFinishedOnce = false;
unsigned long startTime = 0;
unsigned long lastDurationSec = 0;

// Debounce variables
int buttonState = HIGH;
int lastButtonReading = HIGH;
unsigned long lastDebounceTime = 0;
const unsigned long DEBOUNCE_MS = 50;

// Multiplexing state
int activeDigit = 0;
unsigned long lastMuxTime = 0;

void setup() {
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  delay(5);
  buttonState = digitalRead(BUTTON_PIN);
  lastButtonReading = buttonState;

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  pinMode(DIGIT1_PIN, OUTPUT);
  pinMode(DIGIT2_PIN, OUTPUT);
  digitalWrite(DIGIT1_PIN, DIGIT_OFF);
  digitalWrite(DIGIT2_PIN, DIGIT_OFF);

  for (int i = 0; i < 7; i++) {
    pinMode(SEG_PINS[i], OUTPUT);
    digitalWrite(SEG_PINS[i], SEG_OFF);
  }

  Serial.begin(9600);
  Serial.println("READY");
}

void showPattern(int patternIndex) {
  for (int i = 0; i < 7; i++) {
    digitalWrite(SEG_PINS[i], DIGITS[patternIndex][i] ? SEG_ON : SEG_OFF);
  }
}

void refreshDisplay(int leftIndex, int rightIndex) {
  unsigned long now = millis();
  if (now - lastMuxTime < 5) return; // Switch digits every 5 ms
  lastMuxTime = now;

  // Turn both digits OFF first to avoid ghosting
  digitalWrite(DIGIT1_PIN, DIGIT_OFF);
  digitalWrite(DIGIT2_PIN, DIGIT_OFF);

  if (activeDigit == 0) {
    showPattern(leftIndex);
    digitalWrite(DIGIT1_PIN, DIGIT_ON);
    activeDigit = 1;
  } else {
    showPattern(rightIndex);
    digitalWrite(DIGIT2_PIN, DIGIT_ON);
    activeDigit = 0;
  }
}

void loop() {
  unsigned long now = millis();

  // 1. Read & debounce latching push button
  int reading = digitalRead(BUTTON_PIN);
  if (reading != lastButtonReading) {
    lastDebounceTime = now;
  }

  if ((now - lastDebounceTime) > DEBOUNCE_MS) {
    if (reading != buttonState) {
      buttonState = reading;

      if (buttonState == LOW && !isRunning) {
        // Button pushed DOWN -> START timer
        isRunning = true;
        startTime = now;
        digitalWrite(LED_PIN, HIGH);
        Serial.println("START");
      } else if (buttonState == HIGH && isRunning) {
        // Button popped UP -> STOP timer & send result
        isRunning = false;
        hasFinishedOnce = true;
        lastDurationSec = (now - startTime) / 1000UL;
        digitalWrite(LED_PIN, LOW);

        unsigned long mins = lastDurationSec / 60UL;
        unsigned long secs = lastDurationSec % 60UL;

        Serial.print("STOP,");
        if (mins < 10) Serial.print("0");
        Serial.print(mins);
        Serial.print(":");
        if (secs < 10) Serial.print("0");
        Serial.println(secs);
      }
    }
  }
  lastButtonReading = reading;

  // 2. Choose what to show on the two 5161BS displays
  int leftIdx = 10;  // '-'
  int rightIdx = 10; // '-'

  if (isRunning) {
    unsigned long elapsed = (now - startTime) / 1000UL;
    unsigned long val = (elapsed < 60UL) ? elapsed : min(elapsed / 60UL, 99UL);
    leftIdx  = val / 10;
    rightIdx = val % 10;
  } else if (hasFinishedOnce) {
    if (lastDurationSec < 60UL) {
      leftIdx  = lastDurationSec / 10;
      rightIdx = lastDurationSec % 10;
    } else {
      // If >= 1 minute: alternate MM -> SS -> --
      unsigned long phase = (now % 2800UL);
      if (phase < 1200UL) {
        unsigned long mins = min(lastDurationSec / 60UL, 99UL);
        leftIdx  = mins / 10;
        rightIdx = mins % 10;
      } else if (phase < 2400UL) {
        unsigned long secs = lastDurationSec % 60UL;
        leftIdx  = secs / 10;
        rightIdx = secs % 10;
      } else {
        leftIdx = 10;
        rightIdx = 10;
      }
    }
  }

  refreshDisplay(leftIdx, rightIdx);
}