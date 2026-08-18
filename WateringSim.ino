#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <math.h>

#define OLED_SDA 21
#define OLED_SCL 22
#define WATER_PIN 34
#define BUZZER_PIN 25

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define OLED_ADDRESS 0x3C

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

const int EMPTY_READING = 0;
const int FULL_READING = 820;

const int NUM_FRAMES = 21;
const int FRAME_DELAY = 35;

int currentFrame = -1;
float filteredReading = 0;
bool filterStarted = false;
int lastSoundPercent = -1;
bool fullSoundPlayed = false;

void setup() {
  Serial.begin(115200);

  Wire.begin(OLED_SDA, OLED_SCL);

  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) {
    Serial.println("OLED failed to initialize.");
    while (true);
  }

  display.clearDisplay();
  display.display();

  analogReadResolution(12);
  pinMode(WATER_PIN, INPUT);

  ledcAttach(BUZZER_PIN, 2000, 8);
  ledcWriteTone(BUZZER_PIN, 0);

  playAnimationPreview();
  delay(300);
}

void loop() {
  int waterPercent = getWaterPercent();

  if (lastSoundPercent == -1) {
    lastSoundPercent = waterPercent;
  }

  if (waterPercent > lastSoundPercent) {
    for (int p = lastSoundPercent + 1; p <= waterPercent; p++) {
      if (p < 100) {
        playPercentSound(p);
      }
    }
  }

  lastSoundPercent = waterPercent;

  if (waterPercent >= 100 && !fullSoundPlayed) {
    bloomSound();
    fullSoundPlayed = true;
  }

  if (waterPercent < 95) {
    fullSoundPlayed = false;
  }

  int targetFrame = map(waterPercent, 0, 100, 0, NUM_FRAMES - 1);
  targetFrame = constrain(targetFrame, 0, NUM_FRAMES - 1);

  if (targetFrame > currentFrame) {
    for (int frame = currentFrame + 1; frame <= targetFrame; frame++) {
      drawPlantFrame(frame, waterPercent);
      delay(FRAME_DELAY);
      currentFrame = frame;
    }
  } else if (targetFrame < currentFrame) {
    for (int frame = currentFrame - 1; frame >= targetFrame; frame--) {
      drawPlantFrame(frame, waterPercent);
      delay(FRAME_DELAY);
      currentFrame = frame;
    }
  } else {
    drawPlantFrame(currentFrame, waterPercent);
  }

  delay(50);
}

int getWaterPercent() {
  long total = 0;

  for (int i = 0; i < 15; i++) {
    total += analogRead(WATER_PIN);
    delay(2);
  }

  int raw = total / 15;

  if (!filterStarted) {
    filteredReading = raw;
    filterStarted = true;
  } else {
    filteredReading = (filteredReading * 0.65) + (raw * 0.35);
  }

  int smoothedRaw = (int)filteredReading;
  int percent = map(smoothedRaw, EMPTY_READING, FULL_READING, 0, 100);

  percent = constrain(percent, 0, 100);

  Serial.print("RAW: ");
  Serial.print(smoothedRaw);
  Serial.print("    WATER: ");
  Serial.print(percent);
  Serial.println("%");

  return percent;
}

void drawPlantFrame(int frame, int waterPercent) {
  display.clearDisplay();

  drawPot();
  drawPlant(frame);

  if (waterPercent >= 88) {
    drawBloomSparkles(waterPercent);
  }

  drawWaterIndicator(waterPercent);

  display.display();
}

void drawPot() {
  display.drawLine(49, 52, 79, 52, SSD1306_WHITE);
  display.drawLine(50, 53, 78, 53, SSD1306_WHITE);
  display.drawLine(52, 54, 56, 63, SSD1306_WHITE);
  display.drawLine(76, 54, 72, 63, SSD1306_WHITE);
  display.drawLine(56, 63, 72, 63, SSD1306_WHITE);
  display.drawLine(53, 56, 75, 56, SSD1306_WHITE);
}

void drawPlant(int frame) {
  float progress = frame / (float)(NUM_FRAMES - 1);

  int baseX = 64;
  int baseY = 52;

  int tipX = 92 - (28 * progress);
  int tipY = 42 - (31 * progress);

  int bend = tipX - baseX;

  int x1 = baseX + (bend * 0.20);
  int y1 = baseY + ((tipY - baseY) * 0.25);

  int x2 = baseX + (bend * 0.48);
  int y2 = baseY + ((tipY - baseY) * 0.52);

  int x3 = baseX + (bend * 0.76);
  int y3 = baseY + ((tipY - baseY) * 0.78);

  display.drawLine(baseX, baseY, x1, y1, SSD1306_WHITE);
  display.drawLine(x1, y1, x2, y2, SSD1306_WHITE);
  display.drawLine(x2, y2, x3, y3, SSD1306_WHITE);
  display.drawLine(x3, y3, tipX, tipY, SSD1306_WHITE);

  display.drawLine(baseX + 1, baseY, x1 + 1, y1, SSD1306_WHITE);
  display.drawLine(x1 + 1, y1, x2 + 1, y2, SSD1306_WHITE);
  display.drawLine(x2 + 1, y2, x3 + 1, y3, SSD1306_WHITE);

  int leftLength = 6 + (progress * 6);
  int leftTipX = x1 - leftLength;
  int leftTipY = y1 + 4 - (progress * 11);

  display.fillTriangle(x1, y1, leftTipX, leftTipY, x1 - 2, y1 + 2, SSD1306_WHITE);
  display.drawLine(x1, y1, leftTipX, leftTipY, SSD1306_WHITE);

  int rightLength = 6 + (progress * 7);
  int rightTipX = x2 + rightLength;
  int rightTipY = y2 + 5 - (progress * 10);

  display.fillTriangle(x2, y2, rightTipX, rightTipY, x2 + 2, y2 + 2, SSD1306_WHITE);
  display.drawLine(x2, y2, rightTipX, rightTipY, SSD1306_WHITE);

  drawFlower(tipX, tipY, progress);
}

void drawFlower(int centerX, int centerY, float progress) {
  const int PETAL_COUNT = 6;

  float petalLength = 4.0 + (progress * 6.0);
  float closedCenterAngle = 62.0;

  for (int i = 0; i < PETAL_COUNT; i++) {
    float closedAngle = closedCenterAngle + ((i - 2.5) * 6.0);
    float openAngle = -90.0 + (i * 60.0);
    float angle = closedAngle + ((openAngle - closedAngle) * progress);
    float radians = angle * PI / 180.0;

    int endX = centerX + (cos(radians) * petalLength);
    int endY = centerY + (sin(radians) * petalLength);

    display.drawLine(centerX, centerY, endX, endY, SSD1306_WHITE);

    if (progress > 0.15) {
      int petalRadius = progress > 0.55 ? 2 : 1;
      display.fillCircle(endX, endY, petalRadius, SSD1306_WHITE);
    }

    if (progress > 0.70) {
      int middleX = centerX + (cos(radians) * (petalLength - 2));
      int middleY = centerY + (sin(radians) * (petalLength - 2));
      display.drawCircle(middleX, middleY, 2, SSD1306_WHITE);
    }
  }

  if (progress < 0.30) {
    display.fillCircle(centerX, centerY, 1, SSD1306_WHITE);
  } else if (progress < 0.70) {
    display.fillCircle(centerX, centerY, 2, SSD1306_WHITE);
  } else {
    display.fillCircle(centerX, centerY, 3, SSD1306_WHITE);
    display.drawPixel(centerX, centerY, SSD1306_BLACK);
  }
}

void drawBloomSparkles(int percent) {
  int phase = (millis() / 180) % 2;

  if (phase == 0) {
    display.drawPixel(44, 8, SSD1306_WHITE);
    display.drawLine(44, 6, 44, 10, SSD1306_WHITE);
    display.drawLine(42, 8, 46, 8, SSD1306_WHITE);

    display.drawPixel(84, 15, SSD1306_WHITE);
    display.drawLine(84, 13, 84, 17, SSD1306_WHITE);
    display.drawLine(82, 15, 86, 15, SSD1306_WHITE);

    if (percent >= 98) {
      display.drawPixel(48, 27, SSD1306_WHITE);
      display.drawPixel(80, 29, SSD1306_WHITE);
    }
  } else {
    display.drawPixel(48, 17, SSD1306_WHITE);
    display.drawLine(48, 16, 48, 18, SSD1306_WHITE);
    display.drawLine(47, 17, 49, 17, SSD1306_WHITE);

    display.drawPixel(81, 5, SSD1306_WHITE);
    display.drawLine(81, 4, 81, 6, SSD1306_WHITE);
    display.drawLine(80, 5, 82, 5, SSD1306_WHITE);

    if (percent >= 98) {
      display.drawPixel(42, 24, SSD1306_WHITE);
      display.drawPixel(87, 25, SSD1306_WHITE);
    }
  }
}

void drawWaterIndicator(int percent) {
  display.drawPixel(10, 53, SSD1306_WHITE);
  display.drawLine(9, 54, 7, 57, SSD1306_WHITE);
  display.drawLine(11, 54, 13, 57, SSD1306_WHITE);
  display.drawCircle(10, 58, 3, SSD1306_WHITE);

  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(17, 55);
  display.print(percent);
  display.print("%");
}

void playPercentSound(int percent) {
  int frequency = 280 + (percent * 13);

  ledcWriteTone(BUZZER_PIN, frequency);
  delay(7);

  ledcWriteTone(BUZZER_PIN, frequency + 65);
  delay(7);

  ledcWriteTone(BUZZER_PIN, 0);
  delay(3);
}

void bloomSound() {
  int melody[] = {523, 659, 784, 1047, 1319};
  int durations[] = {70, 70, 85, 100, 180};

  for (int i = 0; i < 5; i++) {
    ledcWriteTone(BUZZER_PIN, melody[i]);
    delay(durations[i]);

    ledcWriteTone(BUZZER_PIN, 0);
    delay(20);
  }
}

void playAnimationPreview() {
  for (int frame = 0; frame < NUM_FRAMES; frame++) {
    int previewPercent = map(frame, 0, NUM_FRAMES - 1, 0, 100);
    drawPlantFrame(frame, previewPercent);
    delay(45);
  }

  delay(500);

  for (int frame = NUM_FRAMES - 1; frame >= 0; frame--) {
    int previewPercent = map(frame, 0, NUM_FRAMES - 1, 0, 100);
    drawPlantFrame(frame, previewPercent);
    delay(30);
  }

  currentFrame = 0;
}