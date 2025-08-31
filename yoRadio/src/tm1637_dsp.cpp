/*******************************************************************
Плагин для ёRadio v0.9.434 
для 7 сегментного дисплея на TM1637 
поддерживаются сдисплеи с двоеточием и с десятичными точками 00:00 и 0.0.0.0

- подключение CLK и DIO –  на любые свободные пины , в пределах разумного.
  GPIO12 не использовать будут проблемы с запуском из-заособенностей ESP32
  и тем что CLK и DIO притянуты резисторами к плюсу питания.

- отображается время, номер станции и громкость при изменении
-- дополнительно кратковременно отображаются режимы PLAY, STOP
-- при ошибке отображается буква Е и номер станции 

- дополнительно плагин управляет светодиодом если он назначен
-- в режиме PLAY светодиод периодически вспыхивает как в KaRadio
-- в режиме STOP светодиод не горит
-- в режиме ошибки светодиод горит постоянно

плагин tm1637_dsp.cpp положить рядом с main.cpp, 
никаких библиотек подключать не надо, плагин самодостаточный

плагин работает без дисплея  #define DSP_DUMMY,
а так же с любыми дисплеями, проверял с ST7789,NOKIA5110,ST7735, NEXTION 

xxx https://github.com/e2002/yoradio
*******************************************************************/


#include "Arduino.h"
#include "core/options.h"
#include "core/config.h"
#include "core/telnet.h"
#include "core/player.h"
#include "core/display.h"
#include "core/network.h"
#include "core/netserver.h"
#include "core/controls.h"
#include "core/mqtt.h"
#include "core/optionschecker.h"
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

// Объявления функций
void tm_displayByte(uint8_t bit0, uint8_t bit1, uint8_t bit2, uint8_t bit3);
void createTask();
void loopMyTask(void * pvParameters);
void loop_tm1637();
void info_updating();
void info_play();
void print_seg(float value, byte sym);
void print_rssi();
void clock_seg();
void flash_led();
void tm_init();
void tm_start();
void tm_stop();
bool tm_writeByte(uint8_t b);
void tm_bright(byte b);
void tm_setSegments(const uint8_t segments[], uint8_t length = 4, uint8_t pos = 0);

// Конфигурация пинов
#define CLK 18
#define DIO 19
#define BRIGHT 0 // яркость индикатора 

byte bufseg[] = {0x40, 0x3d, 0x3f, 0x40}; //-GO-
byte mode_inf;
byte vol_old;
byte num_old;
byte errors = 1;

#define STACK_SIZE 1024*2
TaskHandle_t MyTask;

// Параметры станции
#define NUMSTAT config.store.lastStation
#define NUMNEXT display.numOfNextStation
#define VOLUME config.store.volume

// TM1637 функции
#define BITDELAY delayMicroseconds(100)
#define tm_COMM1 0x40
#define tm_COMM2 0xC0
#define tm_COMM3 0x80

const uint8_t digitHEX[] = {
  0x3f, 0x06, 0x5b, 0x4f,
  0x66, 0x6d, 0x7d, 0x07,
  0x7f, 0x6f, 0x00, 0x40
}; // 0-9, пробел, -

void tm_init() {
  pinMode(CLK, INPUT);
  pinMode(DIO, INPUT);
  digitalWrite(CLK, LOW);
  digitalWrite(DIO, LOW);
  uint8_t dispArray[] = {0x6d, 0x78, 0x3f, 0x73};
  tm_setSegments(dispArray); // clear
}

void tm_start() {
  pinMode(DIO, OUTPUT);
  BITDELAY;
}

void tm_stop() {
  pinMode(DIO, OUTPUT);
  BITDELAY;
  pinMode(CLK, INPUT);
  BITDELAY;
  pinMode(DIO, INPUT);
  BITDELAY;
}

bool tm_writeByte(uint8_t b) {
  uint8_t data = b;

  for (uint8_t i = 0; i < 8; i++) {
    pinMode(CLK, OUTPUT);
    BITDELAY;

    if (data & 0x01)
      pinMode(DIO, INPUT);
    else
      pinMode(DIO, OUTPUT);

    BITDELAY;
    pinMode(CLK, INPUT);
    BITDELAY;
    data = data >> 1;
  }

  pinMode(CLK, OUTPUT);
  pinMode(DIO, INPUT);
  BITDELAY;
  pinMode(CLK, INPUT);
  BITDELAY;
  
  uint8_t ack = digitalRead(DIO);
  if (ack == 0)
    pinMode(DIO, OUTPUT);
  
  BITDELAY;
  pinMode(CLK, OUTPUT);
  BITDELAY;

  return ack;
}

void tm_bright(byte b) {
  b = b | 0x08;
  tm_start();
  tm_writeByte(tm_COMM3 + (b & 0x0f));
  tm_stop();
}

void tm_setSegments(const uint8_t segments[], uint8_t length, uint8_t pos) {
  tm_start();
  tm_writeByte(tm_COMM1);
  tm_stop();

  tm_start();
  tm_writeByte(tm_COMM2 + (pos & 0x03));

  for (uint8_t k = 0; k < length; k++)
    tm_writeByte(segments[k]);

  tm_stop();
}

void tm_displayByte(uint8_t bit0, uint8_t bit1, uint8_t bit2, uint8_t bit3) {
  uint8_t dispArray[] = {bit0, bit1, bit2, bit3};
  tm_setSegments(dispArray);
}

// Основные функции дисплея
void clock_seg() {
  uint8_t hrs = network.timeinfo.tm_hour;
  uint8_t mins = network.timeinfo.tm_min;
  static bool p_clk = 0;
  
  if ((hrs / 10) == 0) bufseg[0] = 0;
  else bufseg[0] = digitHEX[(hrs / 10)];
  bufseg[1] = digitHEX[hrs % 10];
  bufseg[2] = digitHEX[mins / 10];
  bufseg[3] = digitHEX[mins % 10];
  p_clk = !p_clk;
  if (p_clk) bufseg[1] |= (0x80);
  tm_setSegments(bufseg);
}

void print_seg(float value, byte sym) {
  if (value > 999 || value < 0) return;

  byte digits[4];
  value = abs(value);
  digits[0] = (int)value / 1000;
  uint16_t b = (int)digits[0] * 1000;
  digits[1] = ((int)value - b) / 100;
  b += digits[1] * 100;
  digits[2] = (int)(value - b) / 10;
  b += digits[2] * 10;
  digits[3] = value - b;

  for (byte i = 0; i < 3; i++) {
    if (digits[i] == 0) digits[i] = 10;
    else break;
  }
  
  bufseg[0] = sym;
  bufseg[1] = digitHEX[digits[1]];
  bufseg[2] = digitHEX[digits[2]];
  bufseg[3] = digitHEX[digits[3]];
  tm_setSegments(bufseg);
}

void print_rssi() {
  int value = WiFi.RSSI();  
  if (value < -99) value = -99;
  
  byte digits[4];
  value = abs(value);
  digits[0] = (int)value / 1000;
  uint16_t b = (int)digits[0] * 1000;
  digits[1] = ((int)value - b) / 100;
  b += digits[1] * 100;
  digits[2] = (int)(value - b) / 10;
  b += digits[2] * 10;
  digits[3] = value - b;

  for (byte i = 0; i < 3; i++) {
    if (digits[i] == 0) digits[i] = 10;
    else break;
  }
  
  bufseg[0] = 0x40;
  bufseg[1] = digitHEX[digits[2]];
  bufseg[2] = digitHEX[digits[3]]; 
  bufseg[3] = 0x5e;
  tm_setSegments(bufseg);
}

void flash_led() {
  if (LED_BUILTIN == 255) return;
  static int frq = 0;
  
  if (errors == 0) {
    digitalWrite(LED_BUILTIN, !LED_INVERT); 
    return;
  }
  
  if (player.status() == STOPPED) {
    digitalWrite(LED_BUILTIN, LED_INVERT); 
    return;
  }
  
  if (player.status() == PLAYING) {
    if (frq > 500) digitalWrite(LED_BUILTIN, !LED_INVERT);
    else digitalWrite(LED_BUILTIN, LED_INVERT);
    frq++; 
    if (frq > 536) frq = 0;
  }
}

// Функции работы с задачами FreeRTOS
void createTask() {
  xTaskCreatePinnedToCore(
    loopMyTask,       // Функция задачи
    "MyTask",         // Имя задачи
    STACK_SIZE,       // Размер стека
    NULL,             // Параметры
    4,                // Приоритет
    &MyTask,          // Дескриптор задачи
    !xPortGetCoreID() // Ядро (0 или 1)
  );
}

void loopMyTask(void * pvParameters) {
  while(true) {
    loop_tm1637();
    vTaskDelay(5);
  }
  vTaskDelete(NULL);
}

// Основной цикл дисплея
void loop_tm1637() {
  static int f_vol = 0;
  static int f_num = 0;
  static byte f_pos = 0;
  
  if (network.timeinfo.tm_year < 100) {
    delay(200);
    bufseg[0] = 0;   
    bufseg[1] = 0;
    bufseg[2] = 0; 
    bufseg[3] = 0; 
    bufseg[f_pos] = 0x40;
    tm_setSegments(bufseg);
    f_pos++;
    if (f_pos == 4) f_pos = 0;
    return;
  }

  flash_led();

  if (VOLUME != vol_old) {
    vol_old = VOLUME;
    f_vol = 100 * 2;
    print_seg(VOLUME, 0x1c);
  }
  
  if (f_vol != 0) {
    f_vol--;
    if (f_vol == 0) f_vol = 0;
    delay(10);
    return;  
  }

  if (NUMSTAT != num_old) {
    num_old = NUMSTAT;
    f_num = 100 * 1;
    print_seg(NUMSTAT, 0x58);
  }
  
  if (f_num != 0) {
    f_num--;
    if (f_num == 0) f_num = 0;
    delay(10);
    return;  
  }

  if (display.mode() == NUMBERS) {
    print_seg(NUMNEXT, 0x63);
    mode_inf = 0;
    delay(10);
    return;
  }
  
  if (display.mode() == UPDATING) {
    info_updating();
    return;
  }
  
  if (display.mode() == PLAYER) {
    info_play();
  }
}

void info_play() {
  static unsigned long lastTime = 0;
  // Управление частотой обновления дисплея (примерно два раза в секунду)
  if (millis() - lastTime < 500) return;
  lastTime = millis();

  // В случае ошибки показываем номер станции с буквой E
  if (errors == 0) {
    print_seg(NUMSTAT, 0x79); // 0x79 - символ "E" для отображения ошибки
    return;
  } 

  // РЕЖИМ ОСТАНОВКИ ВОСПРОИЗВЕДЕНИЯ
  if (player.status() == STOPPED) {
    if (mode_inf > 100) { 
      // Показываем сообщение "StOP" только один раз при остановке
      tm_displayByte(0x6d, 0x78, 0x3f, 0x73); // StOP
      mode_inf++;
      if (mode_inf == 105) mode_inf = 0; // Сбрасываем счетчик режима отображения
      return;
    } 
    
    // После показа "StOP" переходим к отображению только часов
    // Отображаем текущее время на дисплее
    clock_seg();
    
    // Простой счетчик циклов обновления для внутренней синхронизации
    mode_inf++;
    if (mode_inf >= 24) mode_inf = 0;
  }

  // РЕЖИМ ВОСПРОИЗВЕДЕНИЯ
  if (player.status() == PLAYING) {
    if (mode_inf > 100) {
      // Показываем сообщение "PLAY" при начале воспроизведения
      tm_displayByte(0x73, 0x38, 0x77, 0x6e); // PLAY
      mode_inf++;
      if (mode_inf == 105) mode_inf = 0;
      return;
    }

    // Цикл отображения в режиме воспроизведения:
    // 1. Сначала кратко показываем номер станции (4 цикла)
    if (mode_inf < 4) {
      print_seg(NUMSTAT, 0x58); // 0x58 - символ "n" перед номером станции
      mode_inf++;
      return;
    }

    // 2. Затем отображаем часы на оставшееся время цикла
    clock_seg();
    mode_inf++;
    if (mode_inf == 24) mode_inf = 0; // Полный цикл составляет 24 шага
  }
}

void info_updating() {
  tm_displayByte(0x40, 0x3e, 0x73, 0x40); // -UP-
  mode_inf = 0;
}

// Обработчики событий плеера
void player_on_start_play() {
  if (network.timeinfo.tm_year < 100) return;
  tm_displayByte(0x73, 0x38, 0x77, 0x6e); // PLAY
  mode_inf = 101;
}

void player_on_stop_play() {
  tm_displayByte(0x6d, 0x78, 0x3f, 0x73); // StOP
  mode_inf = 101;
}

void player_on_track_change() {
  // Пустая реализация
}

void player_on_station_change() {
  if (config.store.play_mode != player.connecttohost(config.station.url)) {
    errors = 1; 
  } else {
    errors = 0;
  }
}

// Инициализация
void yoradio_on_setup() {
  tm_init();
  tm_bright(BRIGHT);
  tm_setSegments(bufseg);
  delay(1500);
  createTask();
  mode_inf = 5; 
  vol_old = VOLUME;
  num_old = NUMSTAT;
}
