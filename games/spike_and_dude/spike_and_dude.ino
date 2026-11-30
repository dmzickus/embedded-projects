#include <LiquidCrystal_I2C.h>

#include <Wire.h>


int size_x = 20;
int size_y = 4;
LiquidCrystal_I2C lcd(0x27, size_x, size_y);

// obstacle to jump over
uint8_t spike_bits[] = {0x00, 0x00, 0x04, 0x04, 0x04, 0x0e, 0x0e, 0x1f};
uint8_t spike_x_default = size_x - 1;
uint8_t spike_x = spike_x_default;
uint8_t spike_y_default = size_y - 1;
uint8_t spike_y = spike_y_default;
// the running dude
// pretty cool looking
uint8_t dude_bits[] = {0x0e, 0x0e, 0x04, 0x0e, 0x15, 0x04, 0x0a, 0x11};
uint8_t dude_x_default = 2;
uint8_t dude_x = dude_x_default;
uint8_t dude_y_default = size_y - 1;
uint8_t dude_y = dude_y_default;

//very important
//in order to have loading screen
bool dead = true;

int score = 0;
uint8_t score_x = size_x - 4;
uint8_t score_y = 0;
int high_score = 0;
uint8_t high_score_x = size_x - 8;
uint8_t high_score_y = 0;

uint8_t jump_dist = 4;
uint8_t jump_height = size_y / 2;
bool jumping = false;

uint8_t jump_counter = 0;
uint8_t tick_len = 250;

const int button_pin = 2;
int button_state = 0;
int button_delay = 0;

unsigned long time = 0;
unsigned long prev_time = 0;

void setup() {
  lcd.init();
  lcd.backlight();

  lcd.createChar(1,dude_bits);
  lcd.createChar(2,spike_bits);
}

uint8_t dude = byte(1);
uint8_t spike = byte(2);

void loop() {
  if (!dead) {
    update_button();
    advance_tick();
  } else {
    start_game();
  }
}

void update_button() {
  if(button_press() && !jumping && button_delay == 0) {
    jump();
    button_delay = millis();
  } else if (millis() - button_delay >= 1000 && !digitalRead(button_pin)) {
    button_delay = 0;
  }
}

bool button_press() {
  return digitalRead(button_pin);
}

void advance_tick() {
  time = millis();
  if (time - prev_time >= tick_len) {
    //lcd.clear();
    update_dude();
    update_spike();
    check_dead();
    display_score();
    display_high_score();
    prev_time = time;
  }
}

void start_game() {
  new_game_message();
  if (button_press()) {
    reset_game();
  }
}

void new_game_message() {
  //print game over message or something
  lcd.setCursor(4, size_y - 1); // to the right of death
  lcd.print("Press Button");
  //when button is pressed again, reset
}

void reset_game() {
  //lcd.clear(); // clear first
  //no clear: unintentional, but cool effect
  update_high_score();
  reset_dude();
  reset_spike();
  //don't reset time lol
}

void reset_dude() {
  dude_x = dude_x_default;
  dude_y = dude_y_default;
  dead = false;
  //redundant, but can't hurt
  jumping = false;
  jump_counter = 0;
}

void reset_spike() {
  spike_x = spike_x_default;
  spike_y = spike_y_default;
}

void update_dude() {
  dec_jump_counter();
  draw_dude();
}

void update_spike() {
  move_spike();
  draw_spike();
}

bool check_dead() {
  if (dude_x == spike_x && dude_y == spike_y) {
    dead = true;
  }
}

void update_high_score() {
  if (score > high_score) {
    high_score = score;
  }
  score = 0;
  lcd.setCursor(score_x, score_y);
  lcd.print("  ");
}

void display_high_score() {
  lcd.setCursor(high_score_x, high_score_y);
  lcd.print(high_score);
}

void jump() {
  draw_blank(dude_x,dude_y);
  jumping = true;
  dude_y = dude_y_default - jump_height;
  jump_counter = jump_dist;
}

void land() {
  draw_blank(dude_x,dude_y);
  jumping = false;
  dude_y = dude_y + jump_height;
}

void draw_dude() {
  lcd.setCursor(dude_x,dude_y);
  lcd.write(dude);
}

void draw_spike() {
  lcd.setCursor(spike_x,spike_y);
  lcd.write(spike);
}

void draw_blank(int x, int y) {
  lcd.setCursor(x,y);
  lcd.write(' ');
}

void move_spike() {
  draw_blank(spike_x,spike_y);
  spike_x = (spike_x - 1 + spike_x_default) % spike_x_default;
  if (spike_x == 0) {
    update_score();
  }
}

void update_score() {
  score = score + 1;
}

void display_score() {
  lcd.setCursor(score_x,score_y);
  lcd.print(score);  //numbers are special
}

void dec_jump_counter() {
  if (jump_counter > 1) {
    jump_counter = jump_counter - 1;
  } else if (jump_counter == 1) {
    jump_counter = jump_counter - 1;
    land();
  }
}