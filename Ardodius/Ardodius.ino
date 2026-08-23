/*
  Ardodius — an Parodius Based Game For The Arduboy!!
  Author: RetroSketch2025 (Mehrad) concept; implemented modularly for remixing

  Hardware: Pro Micro (ATmega32U4) + Arduboy-compatible 128x64 OLED & buttons
  Library: Arduboy2 & ArduboyTones
*/

// Ardodius.ino

#include <Arduboy2.h>
#include <ArduboyTones.h>
#include <EEPROM.h>
#include "assets.h"
#include "sfx.h"
#include "music.h"

Arduboy2 arduboy;
ArduboyTones tones(arduboy.audio.enabled);

enum class GameState : uint8_t { 
    MENU, 
    LEVEL_INTRO, 
    GAME, 
    GAME_OVER, 
    SCORES,
};

const int MAX_LEVELS = 8;
#define EEPROM_ADDR EEPROM_STORAGE_SPACE_START
const unsigned long COOLDOWN_DURATION = 6000;

struct BulletV {
  int x, y;
  bool active;
};

struct EnemyV {
  int x, y;
  int type;
  int baseY;
  bool active;
  float sinPhase;
  float sinAmplitude;
  float sinFrequency;
  int moveCounter;
  bool movementTypeAssigned;
};

struct ScoreText {
  int x;
  int y;
  int val;
  bool active;
};

GameState currentState = GameState::MENU;

int px = 0, py = 0;
int direction = 0;
int playerHealth = 3;
int score = 0;
unsigned long playerDamageCooldown = 0;

int currentLevel = 1;
int maxUnlockedLevel = 1;
unsigned long waveTimer = 0;
bool waveActive = true;
int enemiesSpawnedInWave = 0;
int totalEnemiesInWave = 0;

int mx = 0, my = 0;
int sx = 0, sy = 0;
float levelTextX = -64;
unsigned long levelTimer = 0;
bool gameOverFlash = false;
unsigned long gameOverTimer = 0;
ScoreText driftingScore = {0, 0, 0, false};
bool showDeleteMessage = false;
unsigned long deleteMessageTimer = 0;

#define MAX_BULLETS 4
BulletV bullets[MAX_BULLETS];
#define MAX_ENEMIES 20
EnemyV enemies[MAX_ENEMIES];

const int PW = 22, PH = 11;
const int MW = 128, MH = 64;
const int SW = 128, SH = 64;
const int BW = 9, BH = 6;
const int EW = 16, EH = 16;
const int speed = 1;
const int SHOT_INTERVAL_FRAMES = 12;
int framesSinceLastShot = 0;

void enterState(GameState newState);
void spawnWave();
void updateEnemy(int py);
void drawHUD();


void saveProgress() {
  // Only save if we are actually progressing
  if (currentLevel > maxUnlockedLevel) {
    maxUnlockedLevel = currentLevel;
    // EEPROM.update is better: it only writes if the value actually changed
    EEPROM.update(EEPROM_ADDR, maxUnlockedLevel);
  }
}

void loadProgress() {
  uint8_t storedValue = EEPROM.read(EEPROM_ADDR);
  
  if (storedValue < 1 || storedValue > MAX_LEVELS) {
    maxUnlockedLevel = 1;
  } else {
    maxUnlockedLevel = storedValue;
  }
  
  currentLevel = maxUnlockedLevel;
}
  
void enterState(GameState newState) {
  currentState = newState;

  switch (newState) {
    case GameState::MENU:
      break;

    case GameState::LEVEL_INTRO:
      levelTextX = -64;
      levelTimer = millis();
      tones.tone(600, 100); 
      break;
      
    case GameState::GAME:
    tones.tones(scoreG);
      playerHealth = 3;
      score = 0;
      playerDamageCooldown = 0;
      px = 60; py = 30;
      enemiesSpawnedInWave = 0;
      totalEnemiesInWave = currentLevel + 2;
      waveActive = true;
      waveTimer = 0;
      spawnWave();
      break;

    case GameState::GAME_OVER:
      tones.tones(SFX_DI_DING);
      gameOverTimer = millis();
      break;

    case GameState::SCORES:
      tones.tones(SFX_COIN);
      break;
  }
}

void spawnWave() {
  int spawned = 0;
  for (int i = 0; i < MAX_ENEMIES && spawned < totalEnemiesInWave; i++) {
    if (!enemies[i].active) {
      int lane = random(0, 3); 
      int spawnY;

      if (lane == 0) spawnY = 15;
      else if (lane == 1) spawnY = 32;
      else spawnY = 49;

      enemies[i].active = true;
      enemies[i].x = 128 + (i * 20);
    
      enemies[i].baseY = spawnY;
      enemies[i].y = spawnY;
      enemies[i].type = random(0, 8);
      enemies[i].sinPhase = random(0, 628) / 100.0;
      enemies[i].sinAmplitude = random(5, 15);
      enemies[i].sinFrequency = 0.05;
      enemies[i].movementTypeAssigned = false;
      spawned++;
    }
  }
  enemiesSpawnedInWave = spawned;
}

void updateEnemy(int playerY) {
  int activeCount = 0;

  for (int i = 0; i < MAX_ENEMIES; i++) {
    if (!enemies[i].active) continue;
    
    activeCount++;

    if (!enemies[i].movementTypeAssigned) {
      enemies[i].sinPhase = random(0, 100);
      enemies[i].movementTypeAssigned = true;
    }

  enemies[i].x -= 1;
  enemies[i].y = enemies[i].baseY + sin(enemies[i].sinPhase) * enemies[i].sinAmplitude;
  enemies[i].sinPhase += enemies[i].sinFrequency;


    if (millis() > playerDamageCooldown) {
      if (enemies[i].x < px + PW && enemies[i].x + EW > px &&
          enemies[i].y < playerY + PH && enemies[i].y + EH > playerY) {
        playerHealth--;
        playerDamageCooldown = millis() + COOLDOWN_DURATION;
        enemies[i].active = false; 
        
        enemiesSpawnedInWave++; 

        if (playerHealth <= 0) enterState(GameState::GAME_OVER);
      }
    }

    if (enemies[i].x < -EW) {
      enemies[i].active = false;
      enemiesSpawnedInWave++;
    }
  }

  if (activeCount == 0 && waveActive) {
    waveActive = false;
    waveTimer = millis();
  }

  if (!waveActive) {
    if (millis() - waveTimer > 4000) {
      
      if (enemiesSpawnedInWave < totalEnemiesInWave) {
        spawnWave();
        waveActive = true;
      } 
      else {
        if (millis() - levelTimer > 60000) {
             if (currentLevel < MAX_LEVELS) {
               currentLevel++;
               saveProgress(); 
               enterState(GameState::LEVEL_INTRO);
             } else {
               enterState(GameState::SCORES);
             }
        } else {
           spawnWave(); 
           waveActive = true;
        }
      }
    }
  }
}

void drawMenu() {
  arduboy.drawBitmap(mx, my, Menu, MW, MH, 1);

  if ((arduboy.pressed(LEFT_BUTTON) && arduboy.pressed(RIGHT_BUTTON)) || 
      (arduboy.pressed(RIGHT_BUTTON) && arduboy.pressed(UP_BUTTON))) {
    currentLevel = 1;
    score = 0;
    saveProgress();
    showDeleteMessage = true;
    deleteMessageTimer = millis();
  }

  if (showDeleteMessage) {
    unsigned long elapsed = millis() - deleteMessageTimer;

    if (elapsed < 4000) {
      // Blink logic
      if ((elapsed / 250) % 2 == 0) {
        int text_y_pos = 18;
        int box_height = 16;
        int box_width = 128;
        int text_offset_x = 2;

        arduboy.fillRect(0, 32 - box_height, box_width, box_height, BLACK); 
        arduboy.setCursor(text_offset_x, text_y_pos); 
        arduboy.setTextColor(WHITE);
        arduboy.print("LEVEL SAVE DELETED");
      }
    } else {
      showDeleteMessage = false;
    }
  }

  if (arduboy.justPressed(A_BUTTON)) {
    enterState(GameState::LEVEL_INTRO);
  }
}

void drawLevelIntro() {
  unsigned long elapsed = millis() - levelTimer;
  if (elapsed < 3000) {
    levelTextX = map(elapsed, 0, 3000, -64, 32);
  } else {
    levelTextX = 32 + (elapsed - 3000) * 0.1; 
    if (levelTextX > 128) enterState(GameState::GAME);
  }

  arduboy.setCursor((int)levelTextX, 30);
  arduboy.print(F("LEVEL "));
  arduboy.print(currentLevel);
}

void drawPlayer() {
  if (arduboy.pressed(LEFT_BUTTON)) px -= speed;
  if (arduboy.pressed(RIGHT_BUTTON)) px += speed;
  if (arduboy.pressed(UP_BUTTON)) { py -= speed; direction = 1; }
  if (arduboy.pressed(DOWN_BUTTON)) { py += speed; direction = -1; }

  if (px < 0) px = 0;
  if (py < 0) py = 0;
  if (px > 128 - PW) px = 128 - PW;
  if (py > 64 - PH) py = 64 - PH;

  if (direction == -1) arduboy.drawBitmap(px, py, VicViperDown, PW, PH, 0);
  else if (direction == 1) arduboy.drawBitmap(px, py, VicViperUp, PW, PH, 0);
  else arduboy.drawBitmap(px, py, VicViperStraight, PW, PH, 0);
}

void drawBullet() {
  if (arduboy.justPressed(A_BUTTON) || arduboy.justPressed(B_BUTTON)) {
    if (framesSinceLastShot >= SHOT_INTERVAL_FRAMES) {
      for (int i = 0; i < MAX_BULLETS; ++i) {
        if (!bullets[i].active) {
          bullets[i].x = px + PW;
          bullets[i].y = py + PH / 2 - BH / 2;
          bullets[i].active = true;
          framesSinceLastShot = 0;
          break;
        }
      }
    }
  } 
  if (!(arduboy.pressed(A_BUTTON) || arduboy.pressed(B_BUTTON))) framesSinceLastShot++;

  for (int i = 0; i < MAX_BULLETS; ++i) {
    if (bullets[i].active) {
      bullets[i].x += 5;
      if (bullets[i].x < WIDTH) {
        arduboy.drawBitmap(bullets[i].x, bullets[i].y, Bullet, BW, BH, 0);
        for (int j = 0; j < MAX_ENEMIES; ++j) {
          if (enemies[j].active) {
            if (bullets[i].x < enemies[j].x + EW && bullets[i].x + BW > enemies[j].x &&
                bullets[i].y < enemies[j].y + EH && bullets[i].y + BH > enemies[j].y) {
              
              bullets[i].active = false;
              enemies[j].active = false;

              int pts = 0;
              if (enemies[j].type <= 2) pts = 20;
              else if (enemies[j].type <= 4) pts = 30;
              else if (enemies[j].type <= 7) pts = 50;
              else pts = 80;

              score += pts;
              
              driftingScore.x = enemies[j].x;
              driftingScore.y = enemies[j].y;
              driftingScore.val = pts;
              driftingScore.active = true;
              break;
            }
          }
        }
      } else {
        bullets[i].active = false;
      }
    }
  }
}

void drawEnemy() {
  for (int i = 0; i < MAX_ENEMIES; ++i) {
    if (enemies[i].active) {
      
      const uint8_t* sprite = getEnemySprite(enemies[i].type);

      arduboy.drawBitmap(
        enemies[i].x, 
        enemies[i].y, 
        sprite, 
        ENEMY_SPRITE_WIDTH, 
        ENEMY_SPRITE_HEIGHT, 
        BLACK
      );
    }
  }
}

void drawHUD() {
  arduboy.setCursor(0, 0);
  arduboy.print(F("H:")); arduboy.print(playerHealth);
  arduboy.setCursor(0, 56);
  arduboy.print(F("S:")); arduboy.print(score);

  if (driftingScore.active) {
    driftingScore.x += 2;
    arduboy.setCursor(driftingScore.x, driftingScore.y);
    arduboy.print(F("+")); arduboy.print(driftingScore.val);
    if (driftingScore.x > 128) driftingScore.active = false;
  }
}

void drawGameOver() {
  arduboy.fillScreen(WHITE);
  arduboy.setCursor(25, 20);
  arduboy.print(F("GAME OVER"));

  if (millis() - gameOverTimer >= 1000) {
    gameOverFlash = !gameOverFlash;
    gameOverTimer = millis();
  }

  if (gameOverFlash) {
    arduboy.setCursor(20, 40);
    arduboy.print(F("PRESS A OR B"));
  }

  if (arduboy.justPressed(A_BUTTON) || arduboy.justPressed(B_BUTTON)) {
    enterState(GameState::MENU);
  }
}

void drawScores() {
  arduboy.fillScreen(WHITE);
  arduboy.setCursor(20, 20);
  arduboy.print(F("WELL DONE!"));
  arduboy.setCursor(25, 40);
  arduboy.print(F("SCORE:")); arduboy.print(score);

  if (arduboy.justPressed(A_BUTTON)) enterState(GameState::MENU);
}

void setup() {
  arduboy.begin();
  arduboy.setFrameRate(60);
  arduboy.audio.begin();
  arduboy.audio.on();
  
  loadProgress();
  enterState(GameState::MENU);
}

void loop() {
  if (!arduboy.nextFrame()) return;
  arduboy.pollButtons();
  arduboy.clear();

  switch (currentState) {
    case GameState::MENU:
      drawMenu();
      break;

    case GameState::LEVEL_INTRO:
      drawLevelIntro();
      break;

    case GameState::GAME:
      arduboy.drawBitmap(sx, sy, Space, SW, SH, 1);
      
      drawPlayer();
      drawBullet();
      drawEnemy();
      updateEnemy(py);
      drawHUD();
      break;

    case GameState::GAME_OVER:
      drawGameOver();
      break;

    case GameState::SCORES:
      drawScores();
      break;

    default:
      enterState(GameState::MENU);
      break;
  }

  arduboy.display();
}