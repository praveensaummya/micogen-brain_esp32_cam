#include <Arduino.h>

const int ledstrip = 2;
const int intake_fan = 0;
const int outtake_fan = 4;
const int mist_maker = 5;

void setup(){

    pinMode(ledstrip, OUTPUT);
    pinMode(intake_fan, OUTPUT);
    pinMode(outtake_fan, OUTPUT);
    pinMode(mist_maker, OUTPUT);

    Serial.begin(115200);

    Serial.println("Teasting beginning....");
    digitalWrite(ledstrip, HIGH);  
    digitalWrite(intake_fan, HIGH);   
    digitalWrite(outtake_fan, HIGH);
    digitalWrite(mist_maker, HIGH);
     

}

void loop(){
    digitalWrite(ledstrip, HIGH);
    delay(2000);
    digitalWrite(intake_fan, HIGH);
    delay(2000);
    digitalWrite(outtake_fan, HIGH);
    delay(2000);
    digitalWrite(mist_maker,HIGH);
    delay(2000);


    digitalWrite(ledstrip, LOW);
    delay(2000);
    digitalWrite(intake_fan, LOW);
    delay(2000);
    digitalWrite(outtake_fan, LOW);
    delay(2000);
    digitalWrite(mist_maker,LOW);
    delay(2000);

}