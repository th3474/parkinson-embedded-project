#include <Arduino.h>
#include <Adafruit_ILI9341.h>
#include <Adafruit_GFX.h>
#include <SPI.h>
#include <Wire.h>
#include <Adafruit_ADXL345_U.h>
#include <Adafruit_Sensor.h>
#include <arduinoFFT.h>

#define TFT_DC 9
#define TFT_CS 10

#define SAMPLE_RATE_HZ 52.0f
#define BUFFER_SIZE 128                 // ~2.46 s window @ 52 Hz

#define TREMOR_MIN_HZ 3.0
#define TREMOR_MAX_HZ 5.0
#define DYS_MIN_HZ    5.0
#define DYS_MAX_HZ    7.0

Adafruit_ILI9341 tft(TFT_DC, TFT_CS);
Adafruit_ADXL345_Unified accel(12345);

volatile bool sampleTick = false;
volatile bool windowReady = false;
volatile size_t bufferIndex = 0;

float sampleBuffer[BUFFER_SIZE];
float fftInput[BUFFER_SIZE];

double fftReal[BUFFER_SIZE];
double fftImag[BUFFER_SIZE];
double fftMag[BUFFER_SIZE / 2];

int rectWidth = 50;
int rectHeight = 150;
int leftX, rightX, topY;


void sampleAcceleration();
void updateBar(int x, int y, int w, int h, int intensity, uint16_t color);

ISR(TIMER1_COMPA_vect) {
  sampleTick = true;
}

void sensorSetup() {
  Wire.begin();

  if (!accel.begin()) {
    Serial.println("ADXL345 not detected");
    while (1);
  }

  accel.setRange(ADXL345_RANGE_2_G);
  accel.setDataRate(ADXL345_DATARATE_100_HZ); 

  // Timer1 → 52 Hz
  TCCR1A = 0;
  TCCR1B = 0;
  OCR1A = 4807;                              // 16MHz / 64 / 52
  TCCR1B |= (1 << WGM12);                   // CTC mode
  TCCR1B |= (1 << CS11) | (1 << CS10);      // prescaler 64
  TIMSK1 |= (1 << OCIE1A);                  // enable interrupt
}

void sampleAcceleration() {
  sensors_event_t event;
  accel.getEvent(&event);

  float mag =
    sqrt(event.acceleration.x * event.acceleration.x +
         event.acceleration.y * event.acceleration.y +
         event.acceleration.z * event.acceleration.z);

  sampleBuffer[bufferIndex++] = mag;

  if (bufferIndex >= BUFFER_SIZE) {
    bufferIndex = 0;
    windowReady = true;
  }
}

void processFFT() {
  float mean = 0;
  for (int i = 0; i < BUFFER_SIZE; i++) mean += sampleBuffer[i];
  mean /= BUFFER_SIZE;

  for (int i = 0; i < BUFFER_SIZE; i++) {
    fftReal[i] = sampleBuffer[i] - mean;
    fftImag[i] = 0.0;
  }

  ArduinoFFT<double> FFT(fftReal, fftImag, BUFFER_SIZE, SAMPLE_RATE_HZ);
  FFT.windowing(FFTWindow::Hamming, FFTDirection::Forward);
  FFT.compute(FFTDirection::Forward);
  FFT.complexToMagnitude();

  float df = SAMPLE_RATE_HZ / BUFFER_SIZE;

  float tremorPower = 0;
  float dysPower = 0;
  float peakFreq = 0;
  float peakMag = 0;

  for (int i = 1; i < BUFFER_SIZE / 2; i++) {
    float freq = i * df;
    float mag = fftReal[i];

    if (mag > peakMag) {
      peakMag = mag;
      peakFreq = freq;
    }

    if (freq >= TREMOR_MIN_HZ && freq <= TREMOR_MAX_HZ)
      tremorPower += mag;

    if (freq >= DYS_MIN_HZ && freq <= DYS_MAX_HZ)
      dysPower += mag;
  }

  int tremorIntensity = 0;
  int dysIntensity = 0;

  if (peakMag > 0.3f) {  
    if (peakFreq >= TREMOR_MIN_HZ && peakFreq <= TREMOR_MAX_HZ) {
      tremorIntensity = constrain((int)(tremorPower * 6.0f), 0, 100);
    }
    else if (peakFreq >= DYS_MIN_HZ && peakFreq <= DYS_MAX_HZ) {
      dysIntensity = constrain((int)(dysPower * 6.0f), 0, 100);
    }
  }

  // Update UI
  updateBar(leftX, topY, rectWidth, rectHeight, tremorIntensity, ILI9341_CYAN);
  updateBar(rightX, topY, rectWidth, rectHeight, dysIntensity, ILI9341_ORANGE);

  tft.setTextSize(2);
  tft.setCursor(10, 30);
  tft.println("Peak Freq: ");
  tft.setCursor(150, 30);
  tft.fillRect(130, 25, 100, 40, ILI9341_PURPLE); // Clear previous
  tft.println(peakFreq);


  if (peakFreq > 3 && peakFreq < 4) {
    tft.fillRect(0, 270, 300, 80, ILI9341_PURPLE);
    tft.setCursor(10,280);
    tft.println("Low Tremor");
  }
  else if (peakFreq >= 4 && peakFreq <= 5) {
    tft.fillRect(0, 270, 300, 80, ILI9341_PURPLE);
    tft.setCursor(10,280);
    tft.println("High Tremor");
  }
  else if (peakFreq > 5 && peakFreq < 6) {
    tft.fillRect(0, 270, 300, 80, ILI9341_PURPLE);
    tft.setCursor(10,280);
    tft.println("Low Dyskinesia");
  }
  else if (peakFreq >= 6 && peakFreq <= 7) {
    tft.fillRect(0, 270, 300, 80, ILI9341_PURPLE);
    tft.setCursor(10,280);
    tft.println("High Dyskinesia");
  }
  else {
    tft.fillRect(0, 270, 300, 80, ILI9341_PURPLE);
    tft.setCursor(10,280);
    tft.println("No Symptoms");
  }

  Serial.print("PeakFreq: ");
  Serial.print(peakFreq);
  Serial.print(" | Tremor: ");
  Serial.print(tremorIntensity);
  Serial.print(" | Dys: ");
  Serial.println(dysIntensity);
}

void setup() {
  Serial.begin(9600);

  tft.begin();
  tft.fillScreen(ILI9341_PURPLE);
  tft.setTextColor(ILI9341_WHITE);
  tft.setTextSize(2);
  tft.setCursor(10, 5);
  tft.println("Parkinson Monitor");

  sensorSetup();

  leftX = tft.width() / 6;
  rightX = tft.width() - rectWidth - tft.width() / 6;
  topY = (tft.height() - rectHeight) / 2;

  tft.drawRect(leftX, topY, rectWidth, rectHeight, ILI9341_CYAN);
  tft.drawRect(rightX, topY, rectWidth, rectHeight, ILI9341_ORANGE);

  // Draw "Threshold" text between the two rectangles
  int thresholdY = rectHeight / 2; // Y-coordinate of the threshold line
  int thresholdTextX = (tft.width() / 2) - 26; // Center the text horizontally between rectangles
  tft.setTextColor(ILI9341_WHITE);
  tft.setTextSize(1);
  tft.setCursor(thresholdTextX, thresholdY + 80);
  tft.println("Threshold");

  tft.setTextSize(1);
  tft.setTextColor(ILI9341_WHITE);
  tft.setCursor(leftX + 3, 70);
  tft.println("Tremors");

  tft.setTextSize(1);
  tft.setTextColor(ILI9341_WHITE);
  tft.setCursor(rightX - 4, 70);
  tft.println("Dyskinesia");
}

void loop() {

  if (sampleTick) {
    sampleTick = false;
    sampleAcceleration();
  }

  if (windowReady) {
    windowReady = false;
    processFFT();
  }
}

void updateBar(int x, int y, int w, int h, int intensity, uint16_t color) {
  int fillH = (intensity * h) / 100;

  tft.fillRect(x + 1, y + 1, w - 2, h - 2, ILI9341_BLACK);
  tft.fillRect(x + 1, y + h - fillH, w - 2, fillH, color);

  tft.drawLine(x, y + h / 2, x + w, y + h / 2, ILI9341_WHITE);
  
}
