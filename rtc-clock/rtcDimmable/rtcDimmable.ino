#include <LiquidCrystal_I2C.h>

#include <Wire.h>

#include "RTClib.h"
 
RTC_DS3231 rtc;

//int ldrPin = A0;
//int pwmPin = 9;
//int bright = 0;

// =========================================

// this is approxamitely all the strings i can store :( ...
// can use up to about 60% of dynamic memory before it starts tripping

String greeting;
String (&greetingRef) = greeting;

const String curTimeInfo = "Current Time:";
const String timeSinceInfo = "Time Together:";
const String timeUntilInfo = "Next Anniv In:";
const String (&curTimeInfoRef) = curTimeInfo;
const String (&timeSinceInfoRef) = timeSinceInfo;
const String (&timeUntilInfoRef) = timeUntilInfo;

// max 5 char
const String prefixes[] = {"Hey-o", "Booya", "*boop", "'Sup", "Heyyy", "Mmmmm", "*kiss", "XOXO", "*wink",
 "G'day"}; // "G'day" also needs to be the last element!!!

// each of these strings use 1% of dynamic memory!!!!!!!!!!
// max 12 char
const String nicknames[] = {"Addie Baddie", "Sweetie", "Come Over", "Cutie Pie", "Addie", "Girlfriend", "Girlie", "Pumpkin", "I Looooove U", "Sorority Gal", "Beautiful", "Gorgeous",
 /*"Delicious",*/ "Hug Incoming", "Call Me", "Soulmate", "Darling", "ILY More", "College Girl", "My Girl", "Thinkng of U", "I Love You!!", "Kissie Face", "Pretty Lady", "Miss Ya!!",
 //"Sweet-sie", "Pumpkin Pie", "Number One", "Deari-o", "Lover", "Bestie", "My Scientist", "My One", "Dear",
 //"Babe", "Baby", "Cutest Girl", "Pretty Girl",
 "Cutie"}; // "Cutie" needs to be the last element because C sucks!!!!

int prefixes_len;
int nicknames_len;

// unsurprisingly, C hates passing around arrays...
int calc_prefixes_len (char last[5]) {
  int i = 0;
  for (; prefixes[i] != last; i++) {}
  return i + 1;
}
int calc_nicknames_len (char last[5]) {
  int i = 0;
  for (; nicknames[i] != last; i++) {}
  return i + 1;
}

// =========================================

const int button_pin = 2;
const int inc_button = 3;
const int dec_button = 4;
int inc_button_state;
int dec_button_state;
int delta_time_seconds = 15;
int cur_screen = 0;
int button_state = 0;
/**
* 0 - off
* 1 - on
* 10 - on turned off
* 11 - long
* 101 - double
*/
int button_start = 0;
long button_time = 0;
const int button_timeout = 1000;
bool just_pressed = false;
long button_delay = 0;
const int button_delay_len = 250;

const DateTime date = DateTime(2023, 5, 20, 21, 27, 53); // May 20, 2023 @ 21:27:53 (9pm);

bool calculated = false;
int update = 1000;
int mode = 0;
/**
* 0 - display current time
* 1 - display total time dating
* 2 - display time until next anniversary
* 3 - display spike and dude
* 4 - display lovie bird
*/

const bool hour24 = false;
bool dst = false;
 
const char daysOfTheWeek[7][4] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};

const int size_x = 20;
const int size_y = 4;
LiquidCrystal_I2C lcd(0x27, size_x, size_y);

DateTime display_date = new DateTime();
String myDate = "";
String myTime = "";
 
void setup () 
{
  lcd.init(); //maybe important too
  //lcd.backlight(); //very important to actually see the lcd
  //lcd.noBacklight();
  //pinMode(pwmPin, OUTPUT);
  pinMode(button_pin, INPUT_PULLUP);
  pinMode(inc_button, INPUT_PULLUP);
  pinMode(dec_button, INPUT_PULLUP);

  Serial.begin(9600);
 
  if (! rtc.begin()) {
    Serial.println("Couldn't find RTC");
    while (1);
  }
  
  prefixes_len = calc_prefixes_len("G'day");
  nicknames_len = calc_nicknames_len("Cutie");
  updateGreeting();
  // gives signal on low, and with the button and floating wire, it has a pull-down resistor that will do an initial triggering
  mode--; // some bug with the button triggers it on start

  DateTime cur = rtc.now();
  //rtc.adjust(DateTime(cur.year()+24,cur.month()+11,cur.day()+20,cur.hour()+16,cur.minute()-40,cur.second()+15)); //funny
  //rtc.adjust(DateTime(cur.year(), cur.month(), cur.day(), cur.hour(), cur.minute(), cur.second()+2));
  //rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
 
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
  //adjustBrightness();
  if (ready()) {
    calc();
    display();
  } else if (digitalRead(button_pin) && button_delay == 0) { // ugly solution but will do for now
    button_delay = millis();
    mode = incMode(mode);
    updateGreeting();
    calc();
    display();
  } else if (millis() - button_delay >= button_delay_len && !digitalRead(button_pin)) {
    button_delay = 0;
  } else if (inc_button_pressed()) {
    inc_time();
    display();
  } else if (dec_button_pressed()) {
    dec_time();
    display();
  } else {
    reset_buttons();
  }
}

void reset_buttons() {
  if (!digitalRead(inc_button)) {
    inc_button_state = false;
  }
  if (!digitalRead(dec_button)) {
    dec_button_state = false;
  }
}

void dec_time() {
  int seconds = rtc.now().second();
  int minutes = rtc.now().minute();
  int hours = rtc.now().hour();
  int days = rtc.now().day();
  int months = rtc.now().month();
  int years = rtc.now().year();
  seconds -= delta_time_seconds;
  if (seconds <= 0) {
    int carry = seconds / 60;
    carry--;
    seconds += 60;
    seconds %= 60;
    minutes += carry;
    if (minutes <= 0) {
      carry = minutes / 60;
      carry--;
      minutes += 60;
      minutes %= 60;
      hours += carry;
      if (hours <= 0) {
        carry = hours / 24;
        carry--;
        hours += 24;
        hours %= 24;
        days += carry;
        if (days < 1) {
          // lets be nice and not decrement by millions of seconds, shall we?
          months--;
          if (months < 1) {
            months = 12;
            years--;
          }
          days = daysInMonth(months, years);
        }
      }
    }
  }
  DateTime change = DateTime(years, months, days, hours, minutes, seconds);
  rtc.adjust(change);
}

void inc_time() {
  int seconds = rtc.now().second();
  int minutes = rtc.now().minute();
  int hours = rtc.now().hour();
  int days = rtc.now().day();
  int months = rtc.now().month();
  int years = rtc.now().year();
  seconds += delta_time_seconds;
  if (seconds >= 60) {
    int carry = seconds / 60;
    seconds %= 60;
    minutes += carry;
    if (minutes >= 60) {
      carry = minutes / 60;
      minutes %= 60;
      hours += carry;
      if (hours >= 24) {
        carry = hours / 24;
        hours %= 24;
        days += carry;
        if (days > daysInMonth(months, years)) {
          // lets be nice and not increment by millions of seconds, shall we?
          days = 1;
          months++;
          if (months > 12) {
            months = 1;
            years++;
          }
        }
      }
    }
  }
  DateTime change = DateTime(years, months, days, hours, minutes, seconds);
  rtc.adjust(change);
}

bool inc_button_pressed () {
  if (digitalRead(inc_button)) {
    if (inc_button_state) {
      return false;
    } else {
      inc_button_state = true;
      return inc_button_state;
    }
  } else {
    return false;
  }
}

bool dec_button_pressed () {
  if (digitalRead(dec_button)) {
    if (dec_button_state) {
      return false;
    } else {
      dec_button_state = true;
      return dec_button_state;
    }
  } else {
    return false;
  }
}

/*
void adjustBrightness () {
  if (millis() - bright >= 100) {
    bright = millis();
    int ldrValue = analogRead(ldrPin);
    int brightness = map(ldrValue, 0, 1023, 0, 255);
    analogWrite(pwmPin, brightness);
  }
}
*/

int incMode (int mode) {
  return (mode + 1) % 3;
}

void updateGreeting () {
  lcd.clear();
  if (random(69) == 21) {
    greeting = "Goose Champagne!";
    return;
  } else if (random(1000) == 69) {
    greeting = "Addie Zickus?";
    return;
  } else if (random(420) == 67) {
    greeting = "Shower Together?";
    return;
  }
  greeting = "";
  greeting += genPrefix();
  greeting += ", ";
  greeting += genName();
  greeting += "!";
}

String genPrefix () {
  int ind = random(prefixes_len);
  return prefixes[ind];
}

String genName () {
  String name = nicknames[random(nicknames_len)];
  return name;
}

bool ready () {
  return millis() % update == 0;
}

void calc () {
  DateTime now = getNow();
  switch (mode) {
    case 1:
      calcTimeTotal(now);
      break;
    case 2:
      calcTimeUntil(now);
      break;
    case 0:
    default:
      calcCurTime(now);
      break;
  }
}

DateTime getNow () {
  DateTime now = rtc.now();
  if (dst) {
    now = adjustHour(now, 1);
  }
  if (newHour(now)) {
    updateGreeting();
  }
  return now;
}

bool newHour (DateTime now) {
  return now.minute() == 0 && now.second() == 0;
}

void adjustDST (DateTime now) {
  if (isStartDST(now)) {
    dst = !dst;
  } else if (isEndDST(now)) {
    dst = !dst;
  }
}

bool isStartDST (DateTime dt) {
  return !dst &&                                 // dst didn't start yet
          dt.dayOfTheWeek() == 0 &&              // it is a sunday
          dt.day() >= 8 && dt.day() <= 14 &&     // second sunday of the month
          dt.month() == 3 &&                     // it is march
          dt.hour() == 2 &&                      // 2 am
          dt.minute() == 0 && dt.second() == 0;  // on the dot
}

bool isEndDST (DateTime dt) {
  return dst &&                                  // dst is up
          dt.dayOfTheWeek() == 0 &&              // it is a sunday
          dt.day() <= 7 &&                       // first sunday of the month
          dt.month() == 11 &&                    // it is november
          dt.hour() == 1 &&                      // 1 am (screeen displays 2 am, so all good)
          dt.minute() == 0 && dt.second() == 0;  // on the dot
}

DateTime adjustHour (DateTime dt, int inc) {
  return new DateTime(dt.year(), 
                      dt.month(),
                      dt.day(),
                      (dt.hour() + inc + 24) % 24,
                      dt.minute(),
                      dt.second());
}

void calcCurTime (DateTime now) {
  display_date = now;
}

void calcTimeTotal (DateTime now) {
  display_date = calcTimeDiff(now, date);
}

void calcTimeUntil (DateTime now) {
  display_date = calcTimeDiff(date, now); // works because we don't care about year!
}

// condense
void parseTimeUntilDate () {
  int Day = display_date.day();
  int Month = display_date.month();

  String strMonth = leadingSpace(Month);
  String strDay = leadingSpace(Day);

  myDate = "";
  myDate += strMonth;
  myDate += "M AND ";
  myDate += strDay;
  myDate += "D";
}

void display () {
  switch (mode) {
    case 1:
      displayTimeSince();
      break;
    case 2:
      displayTimeUntil();
      break;
    case 0:
    default:
      displayCurTime();
      break;
  }
}

void displayCurTime () {
  displayMessage(greetingRef, 0);
  displayMessage(curTimeInfoRef, 1);
  parseCurDate();
  displayMessage(myDate, 2);;
  parseCurTime();
  displayMessage(myTime, 3);
}

void displayTimeSince () {
  displayMessage(greetingRef, 0);
  displayMessage(timeSinceInfoRef, 1);
  parseTimeDiffDate();
  displayMessage(myDate, 2);
  parseTimeDiffTime();
  displayMessage(myTime, 3);
}

void displayTimeUntil () {
  displayMessage(greetingRef, 0);
  displayMessage(timeUntilInfoRef, 1);
  parseTimeUntilDate();
  displayMessage(myDate, 2);
  parseTimeDiffTime();
  displayMessage(myTime, 3); // same as above
}

void displayMessage (const String& message, const int message_y) {
  int message_x = calcCentered(size_x, realSize(message));
  lcd.setCursor(message_x, message_y);
  lcd.print(message);
}

int realSize (const String& message) {
  return message.length();
}

int calcCentered (int total, int length) {
  return (int) ((total - length) / 2);
}

DateTime getNextDate (DateTime now) {
  int year = isFullCycle(now, date, 5) ? now.year() + 1 : now.year();
  int month = date.day();
  int day = date.day();
  int hour = date.hour();
  int minute = date.minute();
  int second = date.second();

  return new DateTime(year, month, day, hour, minute, second);
}

void parseCurDate () {
  myDate = "";
  myDate += daysOfTheWeek[display_date.dayOfTheWeek()];
  myDate += ", ";
  myDate += numToMonth(display_date.month());
  myDate += " ";
  myDate += leadingZero(display_date.day());
  myDate += " ";
  myDate += display_date.year();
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

void parseCurTime () {
  myTime = "";
  myTime += leadingZero(hour24 ? display_date.hour() : display_date.hour() % 12 > 0 ? display_date.hour() % 12 : 12);
  myTime += ":";
  myTime += leadingZero(display_date.minute());
  myTime += ":";
  myTime += leadingZero(display_date.second());
}

void parseTimeDiffDate () {
  myDate = "";
  myDate += leadingSpace(display_date.year() - 2000);
  myDate += "Y ";
  myDate += leadingSpace(display_date.month());
  myDate += "M ";
  myDate += leadingSpace(display_date.day());
  myDate += "D";
}

void parseTimeDiffTime () {
  myTime = "";
  myTime += leadingSpace(display_date.hour());
  myTime += "h ";
  myTime += leadingSpace(display_date.minute());
  myTime += "m ";
  myTime += leadingSpace(display_date.second());
  myTime += "s";
}

// kinda ugly, but no idea why it won't work
String leadingZero (int num) {
  return num < 10 ? "0" + String(num) : num;
}

String leadingSpace (int num) {
  return num < 10 ? " " + String(num) : num;
}

DateTime calcTimeDiff (DateTime cur, DateTime date) {
  int seconds = timeDiff(cur.second(), date.second(), 60, isFullCycle(cur, date, 0)); // 60 seconds in a minute
  int minutes = timeDiff(cur.minute(), date.minute(), 60, isFullCycle(cur, date, 1)); // 60 minutes in an hour
  int hours = timeDiff(cur.hour(), date.hour(), 24, isFullCycle(cur, date, 2)); // 24 hours in a day
  int days = timeDiff(cur.day(), date.day(), daysInMonth(subtractModulo(cur.month(), 1, 12), cur.year()), isFullCycle(cur, date, 3)); // wraps around in a weird way
  int months = timeDiff(cur.month(), date.month(), 12, isFullCycle(cur, date, 4)); // the pattern ; 12 months in a year
  int years = timeDiff(cur.year(), date.year(), 0, isFullCycle(cur, date, 5)); // year only increases!

  return DateTime(years, months, days, hours, minutes, seconds);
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
  return (daysInMonth(((cur.month() - 1) + 12) % 12,cur.year()) - date.day()) + cur.day(); // days passed since last monthly anniversary
}

int daysInMonth (int month, int year) {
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