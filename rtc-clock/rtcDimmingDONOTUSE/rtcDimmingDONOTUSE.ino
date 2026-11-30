#include <LiquidCrystal_I2C.h>

#include <Wire.h>

#include "RTClib.h"
 
RTC_DS3231 rtc;

DateTime date;
DateTime now;
DateTime then;

String dateMyDate;
String dateMyTime;
String nowMyDate;
String nowMyTime;

bool hour24;
 
char daysOfTheWeek[7][4] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};

unsigned long time;

int dimPercent;
int dimCounter;

LiquidCrystal_I2C lcd(0x27, 20, 4);
 
void setup () 
{
  lcd.init(); //maybe important too
  lcd.backlight(); //very important to actually see the lcd
 
  if (! rtc.begin()) {
    Serial.println("Couldn't find RTC");
    while (1);
  }

  date = DateTime(2023,5,20,21,27,53); // May 20, 2023 @ 21:27:53 (9pm)
  hour24 = false;

  dimPercent = 100;
  dimCounter = 0;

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
    //lcd.clear();
    printNow(nowMyDate, nowMyTime);
    printThen(dateMyDate, dateMyTime);
  } else if (time % 1000 == 500) {
    now = rtc.now();
    then = calcTimeDiff(now,date);
    dateMyDate = getDateMyDate(then);
    dateMyTime = getDateMyTime(then);
    nowMyDate = getNowMyDate(now);
    nowMyTime = getNowMyTime(now);
  }
  dim(dimPercent);
}

void dim (int percent) {
  // when percent is 1, no dimming
  // when percent is 100, screen is off
  // when percent is 50, screen is half on, half off
  dimCounter = dimCounter + 1;
  if (dimCounter == (int)(100 / percent)) {
    dimCounter = 0;
    lcd.noBacklight();
    delay(1);
    lcd.backlight();
  }
}

void printNow (String myDate, String myTime) {
  // add am pm check documentation
  lcd.setCursor(2,0);
  lcd.print(myDate);
  lcd.setCursor(6,1);
  lcd.print(myTime);
}

String getNowMyDate (DateTime now) {
  int Day = now.day();
  int Month = now.month();
  int Year = now.year();
  String dofweek = daysOfTheWeek[now.dayOfTheWeek()];

  String strDay = leadingZero(Day);
  String strMonth = numToMonth(Month);

  String myDate = "";
  myDate = myDate + dofweek + ", " + strMonth + " " + strDay + " " + Year;
  
  return myDate;
}

String numToMonth (int month) {
  switch (month) {
    case 1:
      return "Jan";
    case 2:
      return "Feb";
    case 3:
      return "Mar";
    case 4:
      return "Apr";
    case 5:
      return "May";
    case 6:
      return "Jun";
    case 7:
      return "Jul";
    case 8:
      return "Aug";
    case 9:
      return "Sep";
    case 10:
      return "Oct";
    case 11:
      return "Nov";
    case 12:
      return "Dec";
    default:
      return "ILY";
  }
}

String getNowMyTime (DateTime now) {
  int Secs = now.second();
  int Minutes = now.minute();
  int Hours = hour24 ? now.hour() : now.hour() % 12;

  String strSecs = leadingZero(Secs);
  String strMinutes = leadingZero(Minutes);
  String strHours = leadingZero(Hours);

  String myTime = "";
  myTime = myTime + strHours + ":" + strMinutes + ":" + strSecs;

  return myTime;
}

void printThen (String myDate, String myTime) {
  lcd.setCursor(4,2);
  lcd.print(myDate);
  lcd.setCursor(4,3);
  lcd.print(myTime);
}

String getDateMyDate (DateTime then) {
  int Day = then.day();
  int Month = then.month();
  int Year = then.year() - 2000;

  String strYear = leadingSpace(Year);
  String strMonth = leadingSpace(Month);
  String strDay = leadingSpace(Day);

  //give each number 2 digits of room
  //also allows ability to redraw components individualy...
  String myDate = "";
  myDate = myDate + strYear + "Y " + strMonth + "M " + strDay + "D";

  return myDate;
}

String getDateMyTime (DateTime then) {
  int Secs = then.second();
  int Minutes = then.minute();
  int Hours = then.hour();

  String strHours = leadingSpace(Hours);
  String strMinutes = leadingSpace(Minutes);
  String strSecs = leadingSpace(Secs);

  //give each number 2 digits of room
  //also allows ability to redraw components individualy...
  String myTime = "";
  myTime = myTime + strHours + "h " + strMinutes + "m " + strSecs + "s";

  return myTime;
}

String leadingZero (int num) {
  if (num < 10) {
    return "0" + String(num); //idk why typecasting is need
  }
  return "" + String(num); // should be able to just concat, but oh well
}

String leadingSpace (int num) {
  if (num < 10) {
    return " " + String(num); //idk why typecasting is need
  }
  return "" + String(num); // should be able to just concat, but oh well
}

DateTime calcTimeDiff (DateTime cur, DateTime date) {
  int seconds = timeDiff(cur.second(), date.second(), 60, isFullCycle(cur, date, 0)); // 60 seconds in a minute
  int minutes = timeDiff(cur.minute(), date.minute(), 60, isFullCycle(cur, date, 1)); // 60 minutes in an hour
  int hours = timeDiff(cur.hour(), date.hour(), 24, isFullCycle(cur, date, 2)); // 24 hours in a day
  int days = timeDiff(cur.day(), date.day(), getDaysInMonth(subtractModulo(cur.month(), 1, 12), cur.year()), isFullCycle(cur, date, 3)); // wraps around in a weird way
  int months = timeDiff(cur.month(), date.month(), 12, isFullCycle(cur, date, 4)); // the pattern ; 12 months in a year
  int years = timeDiff(cur.year(), date.year(), 0, isFullCycle(cur, date, 5)); // year only increases!

  return DateTime(years,months,days,hours,minutes,seconds);
}

bool isFullCycle (DateTime cur, DateTime date, int index) {
  while (index > 0) {
    index = index - 1;
    int curVal = indexToValue(cur, index);
    int dateVal = indexToValue(date, index);
    if (curVal > dateVal) {
      return true;
    } else if (curVal < dateVal) {
      return false;
    }
  }
  return true;
}

int indexToValue (DateTime dt, int index) {
  switch (index) {
    case 0:
      return dt.second();
    case 1:
      return dt.minute();
    case 2:
      return dt.hour();
    case 3:
      return dt.day();
    case 4:
      return dt.month();
    case 5:
      return dt.year();
    default:
      return 0;
  }
}

int timeDiff (int cur, int date, int wraparound, bool fullCycle) {
  return fullCycle ? subtractModulo(cur,date,wraparound) : subtractModulo(subtractModulo(cur,1,wraparound),date,wraparound);
}

int subtractModulo (int cur, int date, int wraparound) {
  return wraparound > 0 ? (cur - date + wraparound) % wraparound : cur - date;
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