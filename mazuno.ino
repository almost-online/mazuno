#include <U8g2lib.h>  // u8g2 library for drawing on OLED display - needs to be installed in Arduino IDE first
#include <Wire.h>

//U8G2_SH1107_128X128_1_HW_I2C u8g2(U8G2_R0);  // final display, 128x128px [page buffer, size = 128 bytes], HW IIC connection
U8G2_SH1107_PIMORONI_128X128_1_HW_I2C u8g2(U8G2_R0, /*reset=*/U8X8_PIN_NONE);  // final display, 128x128px [page buffer, size = 128 bytes], HW IIC connection

// ===== ВИБІР СПОСОБУ ПІДКЛЮЧЕННЯ ДЖОЙСТИКА =====
#define INPUT_ANALOG  1
#define INPUT_DIGITAL 2

// Залиште потрібний рядок:
#define INPUT_MODE INPUT_DIGITAL
// #define INPUT_MODE INPUT_ANALOG

#if INPUT_MODE == INPUT_ANALOG
  #define JOYSTICK_X A0
  #define JOYSTICK_Y A1
  #define JOYSTICK_SW -1          // -1 = кнопка SW не підключена; вкажіть пін (напр. 7 або A2) для перемикання звуку
  #define JOYSTICK_ORIENTATION 0  // 0 - default, 1 - swapped X, 2 - swapped Y, 3 - swapped both
  #define JOY_LOW_THRESHOLD  150
  #define JOY_HIGH_THRESHOLD 850
#elif INPUT_MODE == INPUT_DIGITAL
  // D2 зайнятий під BUZZER_PIN; якщо плата повернута — поміняйте номери пінів місцями
  #define BTN_UP_PIN    3  // F (вперед / вгору)
  #define BTN_DOWN_PIN  4  // B (назад / вниз)
  #define BTN_LEFT_PIN  5  // L (вліво)
  #define BTN_RIGHT_PIN 6  // R (вправо)
  #define BTN_MID_PIN   7  // M (центр — звук увімк./вимк.)
#else
  #error "Невідомий INPUT_MODE: вкажіть INPUT_ANALOG або INPUT_DIGITAL"
#endif

// Спільні параметри реакції керування
#define DEBOUNCE_MS        20   // Фільтр брязкоту / шуму на порозі, мс
#define REPEAT_DELAY_MS    350  // Пауза перед автоповтором при утриманні, мс
#define REPEAT_INTERVAL_MS 140  // Інтервал автоповтору при утриманні, мс

#define BUZZER_PIN 2

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 128

#define WIDTH 15   // !should be odd number
#define HEIGHT 13  // !should be odd number

#define BLOCK_SIZE 8
#define MENU_HEIGHT 16
#define NODE_COUNT (WIDTH * HEIGHT)
#define SHIFT_X (SCREEN_WIDTH - WIDTH * BLOCK_SIZE) / 2
#define SHIFT_Y (SCREEN_HEIGHT - HEIGHT * BLOCK_SIZE)

#define STEPS_LIMIT 100

#define SNOWMAN 0x2603 /* hex 2603 Snowman */
#define STAR 0x2605    /* hex 2605 Star */
#define HEART 0x2661   /* hex 2661 Heart */
#define CROSS 0x2617   /* hex 2617 Cross */

#define D_RIGHT 1
#define D_DOWN 2
#define D_LEFT 4
#define D_UP 8

#define MAX_BOARD_SIZE 5

// Optimized Struct: Reduced from 6 bytes to 2 bytes per node
typedef struct {
  byte x: 5;     // Node position - less memmory, but faster initialization
  byte y : 5;     // Node position - less memmory, but faster initialization
  void* parent;  // link to the parent
  byte c : 3;  // maze symbol (0-4), needs 3 bits
  byte dirs : 5;    // directions (0-15), needs 4 bits
} Node;

Node nodes[NODE_COUNT];  // Array of nodes

typedef struct {
  byte level;
  unsigned int score;
} ScoreBoard;

ScoreBoard scoreboard[MAX_BOARD_SIZE] = {};
ScoreBoard total_score = {0, 0};

// start point
byte x = 0, y = 1;
byte step_limit = STEPS_LIMIT;
char score[2] = { 0, 0 };  // stars, hearts

// Unified input state (for both analog joystick and 5-button module)
enum BtnId { BTN_UP = 0, BTN_DOWN, BTN_LEFT, BTN_RIGHT, BTN_MID, BTN_COUNT };

#if INPUT_MODE == INPUT_DIGITAL
const uint8_t BTN_PINS[BTN_COUNT] = {
  BTN_UP_PIN, BTN_DOWN_PIN, BTN_LEFT_PIN, BTN_RIGHT_PIN, BTN_MID_PIN
};
#endif

bool btnStable[BTN_COUNT];
bool btnLastRaw[BTN_COUNT];
bool btnRepeating[BTN_COUNT];
bool btnStep[BTN_COUNT];
unsigned long btnLastChange[BTN_COUNT];
unsigned long btnLastRepeat[BTN_COUNT];

bool soundEnabled = true;

void initInput() {
#if INPUT_MODE == INPUT_ANALOG
  pinMode(JOYSTICK_X, INPUT);
  pinMode(JOYSTICK_Y, INPUT);
  if (JOYSTICK_SW >= 0) {
    pinMode((uint8_t)JOYSTICK_SW, INPUT_PULLUP);
  }
#elif INPUT_MODE == INPUT_DIGITAL
  for (uint8_t i = 0; i < BTN_COUNT; i++) {
    pinMode(BTN_PINS[i], INPUT_PULLUP);
  }
#endif

  for (uint8_t i = 0; i < BTN_COUNT; i++) {
    btnStable[i] = false;
    btnLastRaw[i] = false;
    btnRepeating[i] = false;
    btnStep[i] = false;
    btnLastChange[i] = 0;
    btnLastRepeat[i] = 0;
  }
}

void readRawInput(bool raw[BTN_COUNT]) {
#if INPUT_MODE == INPUT_ANALOG
  int xVal = analogRead(JOYSTICK_X);
  int yVal = analogRead(JOYSTICK_Y);

  #if JOYSTICK_ORIENTATION & 1
    raw[BTN_RIGHT] = (xVal > JOY_HIGH_THRESHOLD);
    raw[BTN_LEFT]  = (xVal < JOY_LOW_THRESHOLD);
  #else
    raw[BTN_RIGHT] = (xVal < JOY_LOW_THRESHOLD);
    raw[BTN_LEFT]  = (xVal > JOY_HIGH_THRESHOLD);
  #endif

  #if JOYSTICK_ORIENTATION & 2
    raw[BTN_UP]   = (yVal > JOY_HIGH_THRESHOLD);
    raw[BTN_DOWN] = (yVal < JOY_LOW_THRESHOLD);
  #else
    raw[BTN_UP]   = (yVal < JOY_LOW_THRESHOLD);
    raw[BTN_DOWN] = (yVal > JOY_HIGH_THRESHOLD);
  #endif

  raw[BTN_MID] = (JOYSTICK_SW >= 0) ? (digitalRead((uint8_t)JOYSTICK_SW) == LOW) : false;
#elif INPUT_MODE == INPUT_DIGITAL
  for (uint8_t i = 0; i < BTN_COUNT; i++) {
    raw[i] = (digitalRead(BTN_PINS[i]) == LOW);  // INPUT_PULLUP: LOW = натиснуто
  }
#endif
}

void updateInput() {
  unsigned long now = millis();
  bool raw[BTN_COUNT];
  readRawInput(raw);

  for (uint8_t i = 0; i < BTN_COUNT; i++) {
    btnStep[i] = false;

    if (raw[i] != btnLastRaw[i]) {
      btnLastRaw[i] = raw[i];
      btnLastChange[i] = now;
    }

    if ((now - btnLastChange[i]) >= DEBOUNCE_MS) {
      if (raw[i] != btnStable[i]) {
        btnStable[i] = raw[i];
        if (btnStable[i]) {
          // Щойно натиснуто або відхилено — один крок одразу
          btnStep[i] = true;
          btnLastRepeat[i] = now;
          btnRepeating[i] = false;
        }
      } else if (btnStable[i] && i != BTN_MID) {
        // Автоповтор при утриманні для напрямків (без M / SW)
        unsigned long interval = btnRepeating[i] ? REPEAT_INTERVAL_MS : REPEAT_DELAY_MS;
        if (now - btnLastRepeat[i] >= interval) {
          btnStep[i] = true;
          btnLastRepeat[i] = now;
          btnRepeating[i] = true;
        }
      }
    }
  }
}

void beep(int d = 1) {
  if (!soundEnabled) return;
  digitalWrite(BUZZER_PIN, HIGH);
  delay(d);
  digitalWrite(BUZZER_PIN, LOW);
}

void drawHeader() {
  //  u8g2.setFont(u8g2_font_unifont_t_symbols);
  u8g2.setFont(u8g2_font_8x13_t_symbols);
  u8g2.drawGlyph(8, MENU_HEIGHT, SNOWMAN);
  u8g2.drawGlyph(64, MENU_HEIGHT, STAR);
  u8g2.drawGlyph(94, MENU_HEIGHT, HEART);

  u8g2.setCursor(20, MENU_HEIGHT);
  u8g2.print(step_limit > 0 ? step_limit : 0);
  u8g2.setCursor(74, MENU_HEIGHT);
  u8g2.print(score[0] > 0 ? score[0] : 0);
  u8g2.setCursor(104, MENU_HEIGHT);
  u8g2.print(score[1] > 0 ? score[1] : 0);
}


void draw() {
  byte i, j;
  Node* n;
  drawHeader();
  u8g2.setFont(u8g2_font_6x12_t_symbols);

  // Iterate using coordinates
  for (i = 0; i < WIDTH; i++) {
    for (j = 0; j < HEIGHT; j++) {
      n = nodes + i + j * WIDTH;
      // Use i and j directly instead of n->x, n->y
      switch (n->c) {
        case 1: // Wall
          u8g2.drawBox(i * BLOCK_SIZE + SHIFT_X, SHIFT_Y + j * BLOCK_SIZE, BLOCK_SIZE, BLOCK_SIZE);
          break;
        case 2: // Star
          u8g2.drawGlyph(i * BLOCK_SIZE + SHIFT_X + 1, SHIFT_Y + (j + 1) * BLOCK_SIZE - 1, STAR);
          break;
        case 3: // Heart
          u8g2.drawGlyph(i * BLOCK_SIZE + SHIFT_X + 1, SHIFT_Y + (j + 1) * BLOCK_SIZE - 1, HEART);
          break;
        case 4: // Cross
          if (score[0] <= 0)
            u8g2.drawGlyph(i * BLOCK_SIZE + SHIFT_X + 1, SHIFT_Y + (j + 1) * BLOCK_SIZE - 1, CROSS);
          break;
      }
    }
  }
  u8g2.drawGlyph(x * BLOCK_SIZE + SHIFT_X + 1, SHIFT_Y + (y + 1) * BLOCK_SIZE - 1, SNOWMAN);

}


void calcScore() {
  if (total_score.score > 0 || total_score.level > 0) {
    while (score[0] > 0 || score[1] > 0 || step_limit > 0) {

      if (step_limit > 0) {
        step_limit--;
        total_score.score++;
      }
      // stars
      else if (score[0] > 0) {
        score[0]--;
        if (total_score.score > 0)
            total_score.score--;
      }
      // extra lives
      else if (score[1] > 0) {
        total_score.score += 2;
        score[1]--;
      }


      u8g2.clearBuffer();
      u8g2.firstPage();

      do {
        drawHeader();
        u8g2.setFont(u8g2_font_8x13_t_symbols);
        u8g2.setCursor(16, MENU_HEIGHT + 30);
        u8g2.print(F("Total score:"));
        u8g2.setFont(u8g2_font_ncenB14_tr);
        u8g2.setCursor(50, MENU_HEIGHT + 60);
        u8g2.print(total_score.score);
        u8g2.setCursor(30, MENU_HEIGHT + 90);
        u8g2.print(F("Level: "));
        u8g2.print(total_score.level);
      } while (u8g2.nextPage());

      beep(1);
      // delay(10);
    }

    delay(1000);
  }
}

byte setScore(ScoreBoard total_score) {
  byte i = 0;

  if (scoreboard[MAX_BOARD_SIZE - 1].score > total_score.score)
      return MAX_BOARD_SIZE;

  for (i = MAX_BOARD_SIZE - 1; i > 0; i--) {
    if (scoreboard[i-1].score > total_score.score) {
      break;
    }
    scoreboard[i] = scoreboard[i-1];
  }

  scoreboard[i] = total_score;

  return i;
}

void showScoreBoard(byte pos) {
  u8g2.clearBuffer();
  u8g2.firstPage();
  do {
    u8g2.setFont(u8g2_font_ncenB14_tr);
    u8g2.setCursor(10, 30);
    u8g2.print(F("Score Board"));

    u8g2.setFont(u8g2_font_6x12_t_symbols);
    for (int i = 0; i < MAX_BOARD_SIZE; i++) {
      u8g2.setCursor(10, 55 + i * 12);
      if (i == pos) {
        u8g2.print(F("> "));
      } else {
        u8g2.print(F("  "));
      }
      u8g2.print(i + 1);
      u8g2.print(F(". "));

      if (scoreboard[i].score == 0 && scoreboard[i].level == 0) {
        u8g2.print(F("---"));
      } else {
        u8g2.print(scoreboard[i].score);
        u8g2.print(F(" ("));
        u8g2.print(scoreboard[i].level);
        u8g2.print(F(")"));
      }
    }

    u8g2.setCursor(10, 125);
    u8g2.print(F("You score is "));
    u8g2.print(total_score.score);
    u8g2.print(F(" ("));
    u8g2.print(total_score.level);
    u8g2.print(F(")"));
  } while (u8g2.nextPage());

  delay(5000);
}

void drawStartLevel() {
  calcScore();

  u8g2.clearBuffer();
  u8g2.firstPage();
  do {
    u8g2.setFont(u8g2_font_ncenB14_tr);
    u8g2.setCursor(30, 30);
    u8g2.print(F("Level: "));
    u8g2.print(total_score.level + 1);

    if (total_score.score > 0) {
      u8g2.setFont(u8g2_font_7x13_t_symbols);
      u8g2.setCursor(4, 60);
      u8g2.print(F("Total score: "));
      u8g2.print(total_score.score);
    }
  } while (u8g2.nextPage());


  beep(3);
  delay(20);
  beep(1);
  delay(2000);
}

void gameOver() {
  calcScore();

  u8g2.clearBuffer();
  u8g2.firstPage();
  do {
    u8g2.setFontPosCenter();
    u8g2.setFont(u8g2_font_ncenB14_tr);
    u8g2.setCursor(30, 30);
    u8g2.print(F("Game"));
    u8g2.setCursor(34, 60);
    u8g2.print(F("Over!"));
    u8g2.setFont(u8g2_font_8x13_t_symbols);
    u8g2.setCursor(30, 80);
    u8g2.print(F("Level: "));
    u8g2.print(total_score.level);
    u8g2.setFont(u8g2_font_7x13_t_symbols);
    u8g2.setCursor(3, 100);
    u8g2.print(F("Total score: "));
    u8g2.print(total_score.score);
  } while (u8g2.nextPage());

  beep(1);
  delay(10);
  beep(1);
  delay(20);
  beep(30);
  delay(20);
  beep(1);
  delay(10);
  beep(1);
  delay(20);
  beep(30);

  delay(6000);
  // write score to scoreboard and show the score board
  showScoreBoard(setScore(total_score));

  x = 0;
  y = 1;
  total_score = {0, 0};
  step_limit = 0;
  score[0] = 0;
  score[1] = 0;
  startGame();
}

void openExit() {
  Node* n;
  // get wall nuber
  byte i = random(2, HEIGHT + WIDTH - 1);
  // use for right
  if (i <= HEIGHT) {
    // x = WIDTH-1, y = i
    i = (((i / 2) * 2) - 1);
    n = nodes + (WIDTH - 1) + i * WIDTH;
    n->c = 0;
    // use for bottom
  } else {
    i = ((i / 2) * 2) - HEIGHT;
    // x = i, y = HEIGHT - 1
    n = nodes + i + (HEIGHT - 1) * WIDTH;
    n->c = 0;
  }

  beep(18);
}



void startGame() {
  Node *start, *last;
  drawStartLevel();
  grid_init();

  if (x > 0)
    start = nodes + x + WIDTH;
  else
    start = nodes + 1 + y * WIDTH;

  start->parent = start;
  last = start;
  while ((last = link(last)) != start)
    ;
  // x = 0;
  // y = 1;
  step_limit = STEPS_LIMIT;
}

Node* link(Node* n) {
  // Connect node to a random neigbour
  //  and return next node
  byte x_, y_;
  char dir;
  Node* dest;

  // Nothing
  if (n == NULL) return NULL;

  // while an undefined direction exists
  while (n->dirs) {
    // select a random way
    dir = (1 << (random() % 4));

    // continue when had discover
    if (~n->dirs & dir) continue;

    //  set as discovered
    n->dirs &= ~dir;

    switch (dir) {
      // when Right direction is avaliable
      case D_RIGHT:
        if (n->x + 2 < WIDTH) {
          x_ = n->x + 2;
          y_ = n->y;
        } else
          continue;
        break;

      // Down
      case D_DOWN:
        if (n->y + 2 < HEIGHT) {
          x_ = n->x;
          y_ = n->y + 2;
        } else
          continue;
        break;

      // Left
      case D_LEFT:
        if (n->x - 2 >= 0) {
          x_ = n->x - 2;
          y_ = n->y;
        } else
          continue;
        break;

      // UP
      case D_UP:
        if (n->y - 2 >= 0) {
          x_ = n->x;
          y_ = n->y - 2;
        } else
          continue;
        break;
    }

    // GET node using pointer for speeding up a performance
    dest = nodes + x_ + y_ * WIDTH;

    //  Be sure not a wall
    if (dest->c != 1) {
      if (dest->parent != NULL) continue;

      // set parent as current node
      dest->parent = n;

      // remove wall
      nodes[n->x + (x_ - n->x) / 2 + (n->y + (y_ - n->y) / 2) * WIDTH].c = 0;

      return dest;
    }
  }

  return n->parent;
}

void grid_init() {
  int i, j;
  Node* n;

  // reset score
  score[0] = 0;
  score[1] = 0;
  total_score.level++;

  // init from end to start
  for (i = WIDTH - 1; i >= 0; i--) {
    for (j = HEIGHT - 1; j >= 0; j--) {
      n = nodes + i + j * WIDTH;
      // set clean way
      if (i == x && j == y) {
        n->c = 0;  // clean
        if (x > 0)
          n->dirs = 2;  // Down only
        else
          n->dirs = 1;  // Right only
      } else if (i * j % 2) {
        n->c = (random(1, 4) + 1) % 4;

        if (n->c > 0) {
          if (n->c == 2 && score[0] < total_score.level)
            score[0]++;
          else if (n->c == 3 && score[1] < 2 * total_score.level)
            score[1]++;
          else
            n->c = 0;
        };

        n->dirs = 15;
        // start point
      } else {
        n->c = 1;     // wall
        n->dirs = 0;  // (the) Wall
      }
      n->x = i;
      n->y = j;
      n->parent = nullptr;
    }
  }
}


void setup() {
  u8g2.begin();           // begin the u8g2 library
  u8g2.setContrast(255);  // set display contrast/brightness
  u8g2.clearDisplay();

  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  initInput();

  // if analog input pin 3 is unconnected, random analog
  // noise will cause the call to randomSeed() to generate
  // different seed numbers each time the sketch runs.
  // randomSeed() will then shuffle the random function.
  randomSeed(analogRead(3));

  startGame();
  // openExit();
}

void loop() {
  if (step_limit <= 0) gameOver();

  if (score[0] == 0) {
    score[0] = -1;  // the exist is awaliable
    openExit();
  }

  // get end
  if (x == WIDTH || y == HEIGHT) {
    if (x == WIDTH)
      x = 0;
    else
      y = 0;

    startGame();
  }

  // Read joystick (analog or 5-button digital depending on INPUT_MODE)
  updateInput();
  Node* n;

  // Middle button / SW (if enabled): toggle sound
  if (btnStep[BTN_MID]) {
    soundEnabled = !soundEnabled;
    if (soundEnabled) beep(2);
  }

  // One direction per cycle (prevents diagonal double-step)
  if (btnStep[BTN_RIGHT] && ((x < WIDTH - 1 && nodes[x + 1 + y * WIDTH].c != 1) || x == WIDTH - 1)) {
    // Right
    if (x == 0) {  // start point
      n = nodes + y * WIDTH;
      n->c = 4;  // set cross
    }
    x++;
    beep(1);
    step_limit--;
  } else if (btnStep[BTN_LEFT] && x > 0 && nodes[x - 1 + y * WIDTH].c != 1) {
    // Left
    x--;
    beep(1);
    step_limit--;
  } else if (btnStep[BTN_DOWN] && ((y < HEIGHT - 1 && nodes[x + (y + 1) * WIDTH].c != 1) || y == HEIGHT - 1)) {
    // Down
    if (y == 0) {  // start point
      n = nodes + x;
      n->c = 4;  // set cross
    }
    y++;
    beep(1);
    step_limit--;
  } else if (btnStep[BTN_UP] && y > 0 && nodes[x + (y - 1) * WIDTH].c != 1) {
    // Up
    y--;
    beep(1);
    step_limit--;
  }

  n = nodes + x + y * WIDTH;
  // when pic the star
  if (n->c == 2) {
    score[0]--;
    beep(2);
    beep(1);
    n->c = 0;
    // when pic the heart
  } else if (n->c == 3) {
    score[1]--;
    beep(1);
    beep(2);
    beep(1);
    n->c = 0;
    // increase steps
    step_limit += 4;
  }

  u8g2.firstPage();  // select the first page of the display (page is 128x8px),
                     // since we are using the page drawing method of the u8g2
                     // library
  do {
    draw();
  } while (u8g2.nextPage());

  // delay(10);
}