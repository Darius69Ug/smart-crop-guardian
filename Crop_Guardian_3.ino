#include <dummy.h>

/***************************************************
 SMART CROP GUARDIAN – ESP8266 (NodeMCU)
 Updated:
   - Water pump runs when:
       1. Soil moisture < 26% 
       2. Time is between 5:00 AM and 7:00 AM
       3. Both conditions are true
   - Watering runs for 2 minutes once started
   - Green LED = normal state, Red LED = alert/watering state
   - Data sent to ThingSpeak every 5 seconds
***************************************************/

#include <ESP8266WiFi.h>
#include <ThingSpeak.h>
#include <time.h>

// -----------------------------
// WiFi Credentials
// -----------------------------
const char* ssid = "Raymond";
const char* password = "hello@man@36";

// -----------------------------
// ThingSpeak Settings
// -----------------------------
unsigned long channelID = 3184198;
const char* writeAPIKey = "2V4GKQDPKBEH53RX";
WiFiClient client;

// -----------------------------
// Pin Definitions
// -----------------------------
#define SOIL_PIN A0
#define TRIG_PIN D5
#define ECHO_PIN D6
#define VALVE_PIN D7    // water pump/valve relay
#define GREEN_LED D3
#define RED_LED D4

// -----------------------------
// System Variables
// -----------------------------
int soilMoisture = 0;
long distanceCM = 0;

unsigned long lastSend = 0;
unsigned long sendInterval = 5000;  // 5 seconds

// Watering thresholds and timings
int moistureThreshold = 26;  // Changed to 26% as requested
unsigned long wateringDuration = 2UL * 60UL * 1000UL;  // 2 minutes 
unsigned long wateringStartTime = 0;
bool watering = false;

// Time synchronization variables
bool timeConfigured = false;

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("Starting Smart Crop Guardian...");

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(VALVE_PIN, OUTPUT);
  pinMode(GREEN_LED, OUTPUT);
  pinMode(RED_LED, OUTPUT);

  digitalWrite(VALVE_PIN, LOW);  // pump OFF
  digitalWrite(GREEN_LED, HIGH); // green = normal
  digitalWrite(RED_LED, LOW);

  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\n✓ Connected!");
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());

  ThingSpeak.begin(client);
}

void loop() {

  // Read Soil Moisture
  soilMoisture = map(analogRead(SOIL_PIN), 0, 1023, 100, 0);

  // Read Ultrasonic Distance
  distanceCM = getDistance();

  // Get Current Hour from NTP
  int hourNow = getHour();

  // Debug output
  Serial.println("------------ SENSOR READINGS ------------");
  Serial.print("Soil Moisture (%): "); Serial.println(soilMoisture);
  Serial.print("Ultrasonic Distance (cm): "); Serial.println(distanceCM);
  Serial.print("Current Hour: "); Serial.println(hourNow);
  Serial.print("Watering Status: "); Serial.println(watering ? "ON" : "OFF");
  
  // Display remaining watering time if watering is active
  if (watering) {
    unsigned long elapsed = millis() - wateringStartTime;
    unsigned long remaining = wateringDuration - elapsed;
    Serial.print("Watering time remaining: ");
    Serial.print(remaining / 1000);
    Serial.println(" seconds");
  }
  Serial.println("-----------------------------------------\n");

  // ---------------------------------------------
  // WATERING LOGIC (UPDATED)
  // Conditions to start watering (OR logic):
  // 1. Soil moisture < 26%
  // OR
  // 2. Time is between 5–7 AM
  // OR
  // 3. Both conditions are true
  // 
  // Watering runs for exactly 2 minutes
  // ---------------------------------------------
  if (!watering && (soilMoisture < moistureThreshold || (hourNow >= 5 && hourNow <= 7))) 
  {
    startWatering();
  }

  // Stop watering after 2 minutes (duration changed from 10 to 2 minutes)
  if (watering && (millis() - wateringStartTime > wateringDuration)) {
    stopWatering();
  }

  // Send data to ThingSpeak every 5 seconds
  if (millis() - lastSend >= sendInterval) {
    lastSend = millis();
    sendToThingSpeak();
  }

  delay(100);  // Small delay for stability
}

// ---------------------------------------------------------
// FUNCTIONS
// ---------------------------------------------------------

long getDistance() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);

  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  long duration = pulseIn(ECHO_PIN, HIGH);
  return duration * 0.034 / 2;
}

void startWatering() {
  digitalWrite(VALVE_PIN, HIGH);   // pump ON
  digitalWrite(GREEN_LED, LOW);    // normal OFF
  digitalWrite(RED_LED, HIGH);     // alert ON
  watering = true;
  wateringStartTime = millis();
  Serial.println("💧 Watering started for 2 minutes...");
}

void stopWatering() {
  digitalWrite(VALVE_PIN, LOW);    // pump OFF
  digitalWrite(GREEN_LED, HIGH);   // normal ON
  digitalWrite(RED_LED, LOW);      // alert OFF
  watering = false;
  Serial.println("💧 Watering stopped (2 minutes completed).");
}

void sendToThingSpeak() {
  ThingSpeak.setField(1, soilMoisture);
  ThingSpeak.setField(2, distanceCM);
  ThingSpeak.setField(3, watering ? 1 : 0);

  int status = ThingSpeak.writeFields(channelID, writeAPIKey);

  if (status == 200)
    Serial.println("✓ Data sent to ThingSpeak (5s interval).");
  else {
    Serial.print("✗ ThingSpeak Error: ");
    Serial.println(status);
  }
}

int getHour() {
  // Configure time only once
  if (!timeConfigured) {
    configTime(3 * 3600, 0, "pool.ntp.org", "time.nist.gov");
    delay(1000);  // Give time for configuration
    timeConfigured = true;
  }

  time_t now = time(nullptr);
  
  // Check if time is valid
  if (now > 0) {
    struct tm* p_tm = localtime(&now);
    return p_tm->tm_hour;
  } else {
    Serial.println("⚠ Time not synchronized yet");
    return -1;  // Return invalid hour
  }
}
