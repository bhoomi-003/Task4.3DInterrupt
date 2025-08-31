#include <DHT.h>
#include <RTCZero.h>

// -------------------- Pin Definitions --------------------
#define TRIG_PIN 8   // trigger pin for ultrasonic sensor
#define ECHO_PIN 9   // echo pin for ultrasonic sensor
#define DHT_PIN 7    // data pin for DHT sensor
#define PIR_PIN 10   // data input pin for PIR motion sensor
#define BUTTON_PIN 2 // input pin for push button (with interrupt capability)

#define LED_ULTRASONIC 6 // LED indicator for ultrasonic sensor activity
#define LED_DHT 4        // LED indicator for DHT temperature sensor
#define LED_PIR 3        // LED indicator for PIR motion detection
#define LED_BUTTON 5     // LED indicator for button press state
#define LED_TIMER 11    // LED indicator for timer interrupt 

// -------------------- DHT Setup --------------------
#define DHTTYPE DHT22   // specify that DHT22 sensor model is being used
DHT dht(DHT_PIN, DHTTYPE);    // create DHT object with pin and type

// -------------------- Globals --------------------
volatile bool buttonLedState = false;  // tracks button LED state (volatile for ISR)
volatile bool timerFlag = false;       // flag set by timer interrupt (volatile for ISR)
float distanceThreshold = 20.0;        // distance threshold in cm for ultrasonic sensor
float tempThreshold = 20.0;            // temperature threshold in °C for DHT sensor

// -------------------- RTC Setup --------------------
RTCZero rtc;   // creating a real-time clock object using SAMD21's built-in RTC peripheral

void alarmMatch() {   // ISR that gets called when the timer alarm triggers
  timerFlag = true;    // sets a flag (minimal work in ISR - follows best practices)
  digitalWrite(LED_TIMER, !digitalRead(LED_TIMER)); // Toggle LED3 for timer demonstration
}

// -------------------- ISRs --------------------
void handleButton() {                 // ISR for button press interrupt
  buttonLedState = !buttonLedState;   // toggle button LED state
  digitalWrite(LED_BUTTON, buttonLedState);   // update physical LED
  Serial.println("Button pressed - LED1 toggled via external interrupt"); // Log interrupt event
}

// -------------------- Modular Functions --------------------
float readDistance() {
  digitalWrite(TRIG_PIN, LOW);    // ensure trigger pin is low first
  delayMicroseconds(2);           // wait 2 microseconds for stability
  digitalWrite(TRIG_PIN, HIGH);   // send 10 microsecond trigger pulse
  delayMicroseconds(10);          // hold trigger high for 10 microseconds
  digitalWrite(TRIG_PIN, LOW);    // return trigger to low state

  long duration = pulseIn(ECHO_PIN, HIGH);  // measure duration of echo pulse (time until echo pin goes HIGH then LOW)
  float distance = duration * 0.034 / 2;    // convert time to distance: sound travels at 0.034 cm/microsecond, divide by 2 for round trip
  return distance;
}

void checkUltrasonic() {
  float dist = readDistance();    // get distance measurement in cm
  Serial.print("Distance: ");     // print distance with units
  Serial.print(dist);
  Serial.println(" cm");

  // check if object is within threshold range (0-20 cm)
  if (dist > 0 && dist < distanceThreshold) {
    digitalWrite(LED_ULTRASONIC, HIGH);  // turn on LED - object detected nearby
    Serial.println("Ultrasonic sensor triggered - object detected within range");
  } else {
    digitalWrite(LED_ULTRASONIC, LOW);   // turn off LED - no object or too far
  }
}

void checkDHT() {
  float temp = dht.readTemperature();   // read temperature in Celsius

  if (isnan(temp)) {                     // validate sensor reading (check for Not-a-Number errors)
    Serial.println("DHT read error!");  // print error if sensor reading failed
    return;                             // exit function early on error
  }

  Serial.print("Temperature: ");        // print formatted temperature values
  Serial.print(temp);
  Serial.println(" °C");

  // control LED based on temperature threshold
  if (temp > tempThreshold) {
    digitalWrite(LED_DHT, HIGH);        // turn on LED - temperature above threshold
  } else {
    digitalWrite(LED_DHT, LOW);         // turn off LED - temperature normal
  }
}

void checkPIR() {
  int motion = digitalRead(PIR_PIN);  // read digital value from PIR sensor (HIGH = motion detected)

  Serial.print("Motion: ");           // print status (1 for motion, 0 for no motion)
  Serial.println(motion);

  if (motion == HIGH) {
    digitalWrite(LED_PIR, HIGH);
    Serial.println("PIR sensor triggered - motion detected via timer interrupt polling");
  } else {
    digitalWrite(LED_PIR, LOW);
  }
}

// -------------------- Setup --------------------
void setup() {
  Serial.begin(115200);   // initialize serial communication at 115200 baud rate
  delay(3000);            // wait 3 seconds for serial connection to stabilize
  
  // setting up the pin modes for all the pins being used
  pinMode(TRIG_PIN, OUTPUT);     // ultrasonic trigger pin as output
  pinMode(ECHO_PIN, INPUT);      // ultrasonic echo pin as input
  pinMode(PIR_PIN, INPUT);       // PIR sensor pin as input
  pinMode(BUTTON_PIN, INPUT_PULLUP);  // button pin with internal pull-up resistor

  // configure all LED pins as outputs
  pinMode(LED_ULTRASONIC, OUTPUT);
  pinMode(LED_DHT, OUTPUT);
  pinMode(LED_PIR, OUTPUT);      
  pinMode(LED_BUTTON, OUTPUT);
  pinMode(LED_TIMER, OUTPUT);   // LED used for timer interrupt demonstration

  dht.begin();  // initialize the DHT sensor

  // Setup external interrupt on button pin
  // FALLING trigger: when button pressed (goes from HIGH to LOW due to pull-up configuration)
  attachInterrupt(digitalPinToInterrupt(BUTTON_PIN), handleButton, FALLING);

  // Setup RTC (Real-Time Clock) for timer interrupts
  rtc.begin();                  // initialize the RTC hardware peripheral

  // Set RTC time to compile time (extracted from __TIME__ macro)
  int hours = (__TIME__[0]-'0') * 10 + (__TIME__[1]-'0');   
  int minutes = (__TIME__[3]-'0') * 10 + (__TIME__[4]-'0'); 
  int seconds = (__TIME__[6]-'0') * 10 + (__TIME__[7]-'0'); 
  rtc.setTime(hours, minutes, seconds);     

  rtc.setDate(31, 8, 25);   // set current date for RTC initialization
  rtc.setAlarmSeconds(1);   // set alarm to trigger when seconds value equals 1
  rtc.enableAlarm(rtc.MATCH_SS);  // enable alarm mode: match seconds value (triggers at second 1 of every minute)
  rtc.attachInterrupt(alarmMatch);  // attach interrupt function to RTC alarm

  Serial.println("System started with RTC timer interrupts!");
  Serial.println("Task 4.3D Testing Instructions:");
  Serial.println("1. Press button to toggle LED1 via external interrupt");
  Serial.println("2. Wave hand at ultrasonic sensor to trigger LED2");
  Serial.println("3. Motion detection logged via timer interrupt polling");
  Serial.println("4. Observe LED3 toggling automatically every 2 seconds via timer interrupt");
  Serial.println("5. Check Serial Monitor for sensor readings from timer interrupt");
  Serial.println("-----------------------------------------------");
}

// -------------------- Loop --------------------
void loop() {
  if (timerFlag) {          // check if timer interrupt has occurred (flag set by ISR)
    timerFlag = false;      // reset the flag for next timer interrupt
    
    Serial.println("---------------- Timer Interrupt ----------------");
    // read all sensors (triggered by timer interrupt, not by delay)
    checkUltrasonic();  // read and process ultrasonic distance sensor
    checkDHT();         // read and process temperature sensor
    checkPIR();         // read and process motion sensor
    
    Serial.print("Button LED state: ");  // display current button state
    Serial.println(buttonLedState ? "ON" : "OFF");  // ternary operator for readable output
    Serial.println("-----------------------------------------------");
    
    // Reset alarm for 2-second interval (triggers every 2 seconds)
    // This creates the 2-second timer interval by setting alarm for current second + 2
    rtc.setAlarmSeconds((rtc.getSeconds() + 1) % 60);
  }

  delay(10);  // small delay to prevent CPU overloading while waiting for interrupts
  // Note: This delay doesn't affect timer interrupt timing - hardware interrupts can still occur
}

