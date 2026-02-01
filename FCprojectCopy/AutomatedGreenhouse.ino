#include <DHT.h>
#include <Wire.h>                // For I2C communication
#include <Adafruit_GFX.h>        // Graphics library for the OLED
#include <Adafruit_SSD1306.h>    // OLED display library

// OLED display width and height, change if you have a different model
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

// I2C address for the OLED (usually 0x3C for 128x64 OLEDs)
#define OLED_ADDRESS 0x3C

// Custom I2C pins (use available GPIOs)
#define SDA_PIN 19   // Choose an available GPIO pin for SDA
#define SCL_PIN 18   // Choose an available GPIO pin for SCL

// Create an OLED display object
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// Pin definitions
const int ledPin = 23;         // GPIO pin connected to the LED
const int ldrPin = 34;         // GPIO pin connected to the LDR module (analog input)
const int relayPinF = 22;      // GPIO pin connected to the relay module for fan
const int dhtPin = 5;          // GPIO pin connected to the DHT11 sensor
const int relayPinW = 21;      // GPIO pin connected to the relay module for pump
const int moisturePin = 35;    // GPIO pin connected to the soil moisture sensor (analog input)
const int moistureDigitalPin = 32; // GPIO pin connected to the soil moisture sensor (digital output)

// DHT11 settings
#define DHTTYPE DHT11       // DHT11 sensor type
DHT dht(dhtPin, DHTTYPE);   // Create DHT object

// Threshold values
const int lightThreshold = 2000;      // LDR threshold for low light
const float tempThreshold = 25.0;     // Temperature threshold for fan (°C)
const int moistureThreshold = 600;    // Moisture threshold for analog pump control

// Store the pump state to avoid repeated toggling
bool pumpState = LOW; // Initialize pump state as OFF

// Timing settings
unsigned long previousMillisLDR = 0;
unsigned long previousMillisTemp = 0;
unsigned long previousMillisMoisture = 0;

const long intervalLDR = 1000;        // Read LDR every 1 second
const long intervalTemp = 2000;       // Read temperature every 2 seconds
const long intervalMoisture = 2000;   // Read soil moisture every 2 seconds

void setup() {
  // Initialize pin modes
  pinMode(relayPinF, OUTPUT);
  pinMode(relayPinW, OUTPUT);
  pinMode(ledPin, OUTPUT);
  pinMode(moistureDigitalPin, INPUT); // Set digital soil moisture sensor pin as input

  // Ensure initial states (off)
  digitalWrite(relayPinF, LOW);
  digitalWrite(relayPinW, LOW);
  digitalWrite(ledPin, HIGH);

  // Initialize DHT sensor
  dht.begin();

  // Initialize serial communication for debugging
  Serial.begin(115200);

  // Initialize the I2C bus with custom SDA and SCL pins
  Wire.begin(SDA_PIN, SCL_PIN);  // Set custom SDA and SCL pins for I2C

  // Initialize the OLED display
  if(!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) {
    Serial.println(F("SSD1306 allocation failed"));
    for(;;); // Don't proceed, loop forever
  }

  // Clear the buffer
  display.clearDisplay();
  display.setTextSize(1);      // Normal 1:1 pixel scale
  display.setTextColor(SSD1306_WHITE); // White text
  display.setCursor(0, 0);     // Start at top-left corner
  display.println("System Initializing..");
  display.display();           // Display the initial message
  delay(2000);                 // Wait for 2 seconds
}

// Function to check temperature and control fan
void checkTemperature() {
  float temperature = dht.readTemperature();
  float humidity = dht.readHumidity();

  if (isnan(temperature) || isnan(humidity)) {
    Serial.println("Failed to read from DHT sensor!");
    return;
  }

  Serial.print("Temperature: ");
  Serial.print(temperature);
  Serial.println(" °C");
  Serial.print("Humidity: ");
  Serial.print(humidity);
  Serial.println(" %");

  if (temperature < tempThreshold) {
    digitalWrite(relayPinF, HIGH);  // Turn on fan
    Serial.println("Fan ON");
  } else {
    digitalWrite(relayPinF, LOW);   // Turn off fan
    Serial.println("Fan OFF");
  }

  // Display temperature and humidity on the OLED
  display.clearDisplay();
  display.setCursor(0, 0);
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.print("Temp: ");
  display.print(temperature);
  display.println(" C");
  display.print("Humidity: ");
  display.print(humidity);
  display.println(" %");
}

// Function to check light level and control LED
void checkLightLevel() {
  int ldrValue = analogRead(ldrPin);
  int lightPercentage = map(ldrValue, 0, 4095, 0, 100);  // Map to percentage

  Serial.print("LDR Value: ");
  Serial.println(ldrValue);
  Serial.print("Light Percentage: ");
  Serial.println(lightPercentage);

  if (ldrValue > lightThreshold) {
    digitalWrite(ledPin, LOW);  // Turn on LED
  } else {
    digitalWrite(ledPin, HIGH);  // Turn off LED
  }

  // Display light percentage on the OLED
  display.setCursor(0, 20); // Move down to avoid overlapping text
  display.print("Light: ");
  display.print(lightPercentage);
  display.println("%");
  display.display();  // Update the OLED display
}

// Function to check soil moisture and control pump using both analog and digital signals
void checkSoilMoisture() {
  int moistureValue = analogRead(moisturePin);  // Analog reading
  int moistureDigitalValue = digitalRead(moistureDigitalPin);  // Digital reading
  int moisturePercentage = map(moistureValue, 0, 4095, 100, 0);  // Map to percentage (inverse for moisture)

  Serial.print("Soil Moisture (Analog) Value: ");
  Serial.println(moistureValue);
  Serial.print("Soil Moisture (Analog) Percentage: ");
  Serial.println(moisturePercentage);
  Serial.print("Soil Moisture (Digital) Value: ");
  Serial.println(moistureDigitalValue);

  // Analog control: Only switch the pump state if there's a change in condition
  if (moistureValue < moistureThreshold && !pumpState) {
    // Turn on pump if soil is dry and pump is currently off
    digitalWrite(relayPinW, HIGH);
    pumpState = HIGH;
    Serial.println("Soil is dry, Pump ON (Analog Control)");
  } else if (moistureValue >= moistureThreshold && pumpState) {
    // Turn off pump if soil is moist and pump is currently on
    digitalWrite(relayPinW, LOW);
    pumpState = LOW;
    Serial.println("Soil is moist, Pump OFF (Analog Control)");
  }

  // Digital control: Check the digital output for direct pump control
  if (moistureDigitalValue == LOW) {  // LOW usually means the soil is dry
    digitalWrite(relayPinW, HIGH);
    Serial.println("Soil is dry, Pump ON (Digital Control)");
  } else {
    digitalWrite(relayPinW, LOW);
    Serial.println("Soil is moist, Pump OFF (Digital Control)");
  }

  // Display soil moisture percentage on the OLED
  display.setCursor(0, 40); // Move cursor down for moisture data
  display.print("Moisture: ");
  display.print(moisturePercentage);
  display.println("%");
  display.display();  // Update the OLED display
}

void loop() {
  unsigned long currentMillis = millis();

  // Check temperature and control fan every 2 seconds
  if (currentMillis - previousMillisTemp >= intervalTemp) {
    previousMillisTemp = currentMillis;
    checkTemperature();
  }

  // Check light level and control LED every 1 second
  if (currentMillis - previousMillisLDR >= intervalLDR) {
    previousMillisLDR = currentMillis;
    checkLightLevel();
  }

  // Check soil moisture and control pump every 2 seconds
  if (currentMillis - previousMillisMoisture >= intervalMoisture) {
    previousMillisMoisture = currentMillis;
    checkSoilMoisture();
  }
}