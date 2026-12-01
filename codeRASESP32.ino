/* ------------------------------------------
   codeRASESP32 - single-file version
   Board: ESP32 DOIT DevKit V1
   Libraries needed (Library Manager / manual):
     - Adafruit SSD1306
     - Adafruit GFX Library
     - QTRSensors (Pololu)
     - PIDController (donnycraft1)
   Note: uses ledcSetup()/ledcAttachPin(), so it needs
   the ESP32 Arduino core 2.x (not 3.x).
------------------------------------------ */

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <QTRSensors.h>
#include <PIDController.h>

/* ================= Globals ================= */

#define KP 7
#define KI 0
#define KD 100

// --- Canaux PWM ---
#define CH_RIGHT_FORWARD   0 
#define CH_RIGHT_BACKWARD  1
#define CH_LEFT_FORWARD    2
#define CH_LEFT_BACKWARD   3

#define PIN_START_BUTTON        12

#define PIN_INTEGRED_LED       2

// --- Pins screen ---
#define PIN_SCREEN_SCL         22
#define PIN_SCREEN_SDA         21         

// --- Pins mouteurs ---
#define PIN_RIGHT_FORWARD       33   
#define PIN_RIGHT_BACKWARD      25   
#define PIN_LEFT_FORWARD        32
#define PIN_LEFT_BACKWARD       23
    
// --- Pins capteurs ---
#define PIN_LEFT3_SENSOR       13
#define PIN_LEFT2_SENSOR        14
#define PIN_LEFT1_SENSOR         27
#define PIN_MID_SENSOR          26
#define PIN_RIGHT1_SENSOR        35
#define PIN_RIGHT2_SENSOR       4
#define PIN_RIGHT3_SENSOR      15



typedef enum{
    LEFT3_SENSOR_INDEX = 0,
    LEFT2_SENSOR_INDEX,
    LEFT1_SENSOR_INDEX,
    MID_SENSOR_INDEX,
    RIGHT1_SENSOR_INDEX,
    RIGHT2_SENSOR_INDEX,
    RIGHT3_SENSOR_INDEX,

    SENSOR_COUNT,
} Sensor_Index_t;


typedef enum {
    Color_Black,
    Color_White
}Color_t;



/* ================= Driver_Motor ================= */

// --- Fréquence et résolution ---
#define FREQ                5000
#define RESOLUTION          8


void initMotor(int forwardPin, int backwardPin , int chForward, int chBackward);
void setMotor(int speed, int chForward, int chBackward);

void initMotor(int forwardPin, int backwardPin, int chForward, int chBackward) {
    pinMode(forwardPin,OUTPUT);
    pinMode(backwardPin,OUTPUT);
    ledcSetup(chForward, FREQ, RESOLUTION);
    ledcAttachPin(forwardPin, chForward);

    ledcSetup(chBackward, FREQ, RESOLUTION);
    ledcAttachPin(backwardPin, chBackward);
}

void setMotor(int speed, int chForward, int chBackward) {
    speed = constrain(speed, -255, 255);

    if (speed > 0) {
        ledcWrite(chForward, abs(speed));
        ledcWrite(chBackward, 0);
    } else if (speed < 0) {
        ledcWrite(chForward, 0);
        ledcWrite(chBackward, abs(speed));
    } else {
        ledcWrite(chForward, 0);
        ledcWrite(chBackward, 0);
    }
}

/* ================= Driver_QTR ================= */

#define CALIBRATION_TIME 100

class Driver_QTR : public QTRSensors{
public:
    uint16_t sensorValues[SENSOR_COUNT];
    
    void initQTR();
    void calibrateQTR();
    uint16_t getCalibratedSensorValue( uint8_t i);
    uint16_t getRawSensorValue( uint8_t i);
    
    void printCalibratedSensorValues();
    void printRawValues();
    uint16_t readBlackLine();
    uint16_t readWhiteLine();

};

void Driver_QTR::initQTR() {
    pinMode(PIN_LEFT3_SENSOR, INPUT);
    pinMode(PIN_LEFT2_SENSOR, INPUT);
    pinMode(PIN_LEFT1_SENSOR, INPUT);
    pinMode(PIN_MID_SENSOR, INPUT);
    pinMode(PIN_RIGHT1_SENSOR, INPUT);
    pinMode(PIN_RIGHT2_SENSOR, INPUT);
    pinMode(PIN_RIGHT3_SENSOR, INPUT);
    setTypeAnalog();
    setSensorPins((const uint8_t[]){PIN_LEFT3_SENSOR,PIN_LEFT2_SENSOR, PIN_LEFT1_SENSOR, PIN_MID_SENSOR, PIN_RIGHT1_SENSOR, PIN_RIGHT2_SENSOR,PIN_RIGHT3_SENSOR},
                  SENSOR_COUNT);
}

void Driver_QTR::calibrateQTR() {
    
    for (uint16_t i = 0; i < CALIBRATION_TIME; i++) {
        calibrate();
    }

}

uint16_t Driver_QTR::getCalibratedSensorValue(uint8_t i) {
    readCalibrated(sensorValues);
    return sensorValues[i];
}

uint16_t Driver_QTR::getRawSensorValue(uint8_t i) {
    read(sensorValues);
    return sensorValues[i];
}

void Driver_QTR::printCalibratedSensorValues() {
    readCalibrated(sensorValues);
    for (uint16_t i = 0; i < SENSOR_COUNT; i++) {
        Serial.print(sensorValues[i]);
        Serial.print('\t');
    }
    Serial.println();
}

void Driver_QTR::printRawValues() {
    read(sensorValues);
    for (uint16_t i = 0; i < SENSOR_COUNT; i++) {
        Serial.print(sensorValues[i]);
        Serial.print('\t');
    }
    Serial.println();
}

uint16_t Driver_QTR::readBlackLine() {
    return readLineBlack(sensorValues);
}

uint16_t Driver_QTR::readWhiteLine() {
    return readLineWhite(sensorValues);
}


/* ================= Driver_OLED ================= */

// Taille de l'écran OLED
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

class Driver_OLED {
public:
    void initOLED();
    void clear();
    void displayText(const String &line1, const String &line2 = "", const String &line3 = "");
    void displayPID(float kp, float ki, float kd);
    void displayRobotState(const String &state);
};

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

void Driver_OLED::initOLED() {
    Wire.begin(PIN_SCREEN_SDA, PIN_SCREEN_SCL);
    if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) { // adresse I2C standard
        Serial.println("❌ Erreur: OLED non détecté !");
        while (true); // bloque si écran absent
    }
    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(1);
    display.setCursor(10, 20);
    display.println("OLED Ready!");
    display.display();
    delay(1000);
}

void Driver_OLED::clear() {

    display.clearDisplay();
}

void Driver_OLED::displayText(const String &line1, const String &line2, const String &line3) {

    display.clearDisplay();
    display.setTextSize(2);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(10, 20);
    display.println(line1);
    if (line2 != "") display.println(line2);
    if (line3 != "") display.println(line3);
    display.display();
}

void Driver_OLED::displayPID(float kp, float ki, float kd) {

    display.clearDisplay();
    display.setCursor(10, 20);
    display.setTextSize(1);
    display.println("PID Values:");
    display.printf("Kp: %.2f\nKi: %.2f\nKd: %.2f\n", kp, ki, kd);
    display.display();
}

void Driver_OLED::displayRobotState(const String &state) {

    display.clearDisplay();
    display.setTextSize(2);
    display.setCursor(10, 20);
    display.println(state);
    display.display();
}


/* ================= Driver_Robot ================= */

Driver_OLED oled;

#define DEFAULT_SETPOINT (int)((SENSOR_COUNT - 1) * 1000 / 2)


Driver_QTR qtr;
PIDController pid;


void initMotors(){
    initMotor(PIN_RIGHT_FORWARD,PIN_RIGHT_BACKWARD,CH_RIGHT_FORWARD,CH_RIGHT_BACKWARD);
    initMotor(PIN_LEFT_FORWARD,PIN_LEFT_BACKWARD,CH_LEFT_FORWARD,CH_LEFT_BACKWARD);
}

void initRobot(){

  oled.initOLED();
  

  initMotors();
  qtr.initQTR();
  setRobotSpeed(150,-150);
  
  oled.displayText("Calibration...", "", "");
  qtr.calibrateQTR();
  
  setRobotSpeed(0,0);
  oled.displayText("Calibration OK", "PID setup...", "");

  pid.begin();
  pid.tune(KP,KI,KD);
  pid.minimize(100); 
  pid.limit(-512, 512);
  pid.setpoint(DEFAULT_SETPOINT);

  oled.displayPID(KP, KI, KD);
  
  
  pinMode(PIN_START_BUTTON, INPUT_PULLUP);
  pinMode(LED_BUILTIN, OUTPUT);
  
  

  while(digitalRead(PIN_START_BUTTON) == HIGH){
    setRobotSpeed(0,0);
  }

  oled.displayRobotState("GO!");
  
  delay(100);

  oled.displayText("!FRANKY!");
  oled.displayText("");
}

void setRobotSpeed(int leftSpeed,int rightSpeed){
  setMotor(leftSpeed, CH_LEFT_FORWARD, CH_LEFT_BACKWARD);
  setMotor(rightSpeed*(1-0.09), CH_RIGHT_FORWARD, CH_RIGHT_BACKWARD);
}
void setPidParams(int kp,int ki,int kd){
  pid.tune(kp,ki,kd);
}

void forward(int speed){
  setRobotSpeed(speed,speed);
}

void backward(int speed){
  setRobotSpeed(-speed,-speed);
}

void TurnLeft(int leftSpeed,int rightSpeed){
  setRobotSpeed(-leftSpeed,rightSpeed);
}

void TurnRight(int leftSpeed,int rightSpeed){
  setRobotSpeed(leftSpeed,-rightSpeed);
}

void stopRobotForever(){
  while(true){
    setRobotSpeed(0,0);
  }
}

void printCalibratedSensorValues(){;
    qtr.printCalibratedSensorValues();
}

void printRawSensorValues(){
  qtr.printRawValues();
}

uint16_t getCalibratedSensorValue(Sensor_Index_t i){
   return qtr.getCalibratedSensorValue(i);
}

uint16_t getRawSensorValue(Sensor_Index_t i){
   return qtr.getRawSensorValue(i);
}


Color_t getSensorColor(Sensor_Index_t i){
    if (qtr.getCalibratedSensorValue(i)>500){
        return Color_Black;
    }
    return Color_White;
}

void followBlackLine(int speed){
    int currentPos = qtr.readBlackLine();
    int pidOutput = pid.compute(currentPos);
    setRobotSpeed(speed - pidOutput, speed + pidOutput);
}

void followWhiteLine(int speed){
    int currentPos = qtr.readWhiteLine();
    int pidOutput = pid.compute(currentPos);
    setRobotSpeed(speed - pidOutput, speed + pidOutput);
}


/* ================= Parts ================= */

#define XLEFT_SENSOR_INDEX       LEFT3_SENSOR_INDEX
#define LEFT_SENSOR_INDEX        LEFT2_SENSOR_INDEX
#define MID_LEFT_SENSOR_INDEX    LEFT1_SENSOR_INDEX
#define MID_RIGHT_SENSOR_INDEX   RIGHT1_SENSOR_INDEX
#define RIGHT_SENSOR_INDEX       RIGHT2_SENSOR_INDEX
#define XRIGHT_SENSOR_INDEX      RIGHT3_SENSOR_INDEX

#define XLEFT_IN_BLACK          (Color_Black == getSensorColor(XLEFT_SENSOR_INDEX))
#define LEFT_IN_BLACK          (Color_Black == getSensorColor(LEFT_SENSOR_INDEX))
#define MID_LEFT_IN_BLACK           (Color_Black == getSensorColor(MID_LEFT_SENSOR_INDEX))
#define MID_IN_BLACK            (Color_Black == getSensorColor(MID_SENSOR_INDEX))
#define MID_RIGHT_IN_BLACK          (Color_Black == getSensorColor(MID_RIGHT_SENSOR_INDEX))
#define RIGHT_IN_BLACK         (Color_Black == getSensorColor(RIGHT_SENSOR_INDEX))
#define XRIGHT_IN_BLACK         (Color_Black == getSensorColor(XRIGHT_SENSOR_INDEX))

#define XLEFT_IN_WHITE          (Color_White == getSensorColor(XLEFT_SENSOR_INDEX))
#define LEFT_IN_WHITE          (Color_White == getSensorColor(LEFT_SENSOR_INDEX))
#define MID_LEFT_IN_WHITE           (Color_White == getSensorColor(MID_LEFT_SENSOR_INDEX))
#define MID_IN_WHITE            (Color_White == getSensorColor(MID_SENSOR_INDEX))
#define MID_RIGHT_IN_WHITE          (Color_White == getSensorColor(MID_RIGHT_SENSOR_INDEX))
#define RIGHT_IN_WHITE         (Color_White == getSensorColor(RIGHT_SENSOR_INDEX))
#define XRIGHT_IN_WHITE         (Color_White == getSensorColor(XRIGHT_SENSOR_INDEX))

#define ALL_IN_WHITE            (XLEFT_IN_WHITE && LEFT_IN_WHITE && MID_LEFT_IN_WHITE && MID_IN_WHITE && MID_RIGHT_IN_WHITE && RIGHT_IN_WHITE && XRIGHT_IN_WHITE)
#define ALL_IN_BLACK            (XLEFT_IN_BLACK && LEFT_IN_BLACK && MID_LEFT_IN_BLACK && MID_IN_BLACK && MID_RIGHT_IN_BLACK && RIGHT_IN_BLACK && XRIGHT_IN_BLACK)

void allParts() {
  followBlackLine(150);
}

/* ================= Main ================= */

void setup() {
  Serial.begin(115200);
  initRobot();
  Serial.println("Start");
}

void loop() {
  allParts();
}
