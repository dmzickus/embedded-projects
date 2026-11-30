#include <LiquidCrystal_I2C.h>

#include <Wire.h>

#include "RTClib.h"
 
RTC_DS3231 rtc;

DateTime date;
 
char daysOfTheWeek[7][4] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};

unsigned long time;
 
int Day; 
int Month;
int Year; 
int Secs;
int Minutes;
int Hours;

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

  date = DateTime(2023,5,20,21,0,0); // May 20, 2023 @ 21:00:00 (9pm)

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
    now = calcTimeDiff(date, now);

    lcd.clear();
    Day = now.day();
    Month = now.month();
    Year = now.year() - 2000;
    Secs = now.second();
    Minutes = now.minute();
    Hours = now.hour();
    dofweek = daysOfTheWeek[now.dayOfTheWeek()];
  
    //give each number 2 digits of room
    //also allows ability to redraw components individualy...
    myDate = myDate + Year + "Y " + Month + "M " + Day + "D";
    myTime = myTime + Hours + "h " + Minutes + "m " + Secs + "s";
    // to make this less blinky (updating everything every second)
    // keep track of the previous values of these variables
    // and only update the needed ones
    // may need to convert everything into leading zero
    // or do extra calculations, but would help a lot
    // add am pm check documentation

    /*myDate = now.unixtime();
    myTime = date;
    long sub = now.unixtime() - date;*/

    lcd.setCursor(0,0);
    lcd.print(myDate);
    lcd.setCursor(0,1);
    lcd.print(myTime);
    //lcd.setCursor(0, 2);
    //lcd.print(sub);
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

DateTime calcTimeDiff (DateTime cur, DateTime date) {
  int years = cur.year() - date.year(); // year only increases!
  int months = cur.month() >= date.month() ? cur.month() - date.month() : 12 - (date.month() - cur.month()); // the pattern ; 12 months in a year
  int days = cur.day() >= date.day() ? cur.day() - date.day() : calcDayDiff(cur, date); // wraps around in a weird way
  int hours = cur.hour() >= date.hour() ? cur.hour() - date.hour() : 24 - (date.hour() - cur.hour()); // 24 hours in a day
  int minutes = cur.minute() >= date.minute() ? cur.minute() - date.minute() : 60 - (date.minute() - cur.minute()); // 60 minutes in an hour
  int seconds = cur.second() >= date.second() ? cur.second() - date.second() : 60 - (date.second() - cur.second()); // 60 seconds in a minute

  return DateTime(years,months,days,hours,minutes,seconds);
}

/**
* Assume cur day is less than date day
*/
int calcDayDiff (DateTime cur, DateTime date) {
  return (getDaysInMonth(((cur.month() - 1) + 12) % 12,cur.year()) - date.day()) + cur.day(); // days passed since last monthly anniversary
}

int getDaysInMonth (int month, int year) {
  switch (month) {
    case 1:
    case 3:
    case 5:
    case 7:
    case 8:
    case 10:
    case 12:
      return 31; // Jan Mar May Jul Aug Oct Dec
    case 2:
      return year % 4 == 0 ? 29 : 28; // February + Leap Year
    default:
    return 30; // Apr Jun Sep Nov ; and normal month length too
  }
}