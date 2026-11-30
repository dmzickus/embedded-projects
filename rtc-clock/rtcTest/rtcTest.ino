#include <LiquidCrystal_I2C.h>

#include <Wire.h>

#include "RTClib.h"
 
RTC_DS3231 rtc;
 
char daysOfTheWeek[7][4] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
 
int Day; 
int Month;
int Year; 
int Secs;
int Minutes;
int Hours;

unsigned long time;

String strSecs;
String strMinutes;
String strHours;
 
String dofweek; // day of week
 
String myDate; 
String myTime;

LiquidCrystal_I2C lcd(0x27, 20, 4);
 
void setup () 
{
  lcd.init(); //maybe important too
  lcd.backlight(); //very important to actually see the lcd
 
  if (! rtc.begin()) {
    Serial.println("Couldn't find RTC");
    while (1);
  }

  //DateTime cur = rtc.now();

  //rtc.adjust(DateTime(cur.year()+24,cur.month()+10,cur.day()+3,cur.hour()+23,cur.minute()+5,cur.second()+5)); //funny
  //rtc.adjust(DateTime(cur.year(),cur.month(),cur.day(),cur.hour(),cur.minute(),cur.second()+3));
 
  if (rtc.lostPower()) {
    //Serial.println("RTC lost power!");
    lcd.setCursor(0, 3);
    lcd.print("RTC lost power!");
  
  // Comment out below lines once you set the date & time.
    // Following line sets the RTC to the date & time this sketch was compiled
    //rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
  
    // Following line sets the RTC with an explicit date & time
    // for example to set January 27 2017 at 12:56 you would call:
    // rtc.adjust(DateTime(2017, 1, 27, 12, 56, 0));
  }
}
 
void loop () {
  time = millis();
  if (time % 1000 == 0) {
    DateTime now = rtc.now();
    lcd.clear();
    Day = now.day();
    Month = now.month();
    Year = now.year();
    Secs = now.second();
    Minutes = now.minute();
    Hours = now.hour();
    dofweek = daysOfTheWeek[now.dayOfTheWeek()];

    strSecs = leadingZero(Secs);
    strMinutes = leadingZero(Minutes);
    strHours = leadingZero(Hours);
  
    myDate = myDate + dofweek + " " + Month + "/" + Day + "/" + Year;
    myTime = myTime + strHours + ":" + strMinutes + ":" + strSecs;
    // to make this less blinky (updating everything every second)
    // keep track of the previous values of these variables
    // and only update the needed ones
    // may need to convert everything into leading zero
    // or do extra calculations, but would help a lot
    // add am pm check documentation
    lcd.setCursor(0,0);
    lcd.print(myDate);
    lcd.setCursor(0,1);
    lcd.print(myTime);
    myDate = "";
    myTime = "";
  }
}

String leadingZero (int num) {
  if (num < 10) {
    return "0" + String(num); //idk why typecasting is need
  }
  return "" + String(num); // should be able to just concat, but oh well
}