// Тест эффекта "Змейка" на реальной матрице: сколько кадров действительно дошло до панели.
//
//   pio run -e snake_test -t upload -t monitor        (Serial 115200)
//
// FastLED на ESP8266 обрывает передачу кадра, если один бит затянулся, например
// из-за чтения кода из flash. Обрыв виден только изнутри драйвера, поэтому
// здесь включён его счётчик успешно переданных кадров (_frame_cnt).
//
// После старта сам проходит три этапа:
//   p - точка пробегает все 256 клеток без модели (проверка панели и проводки)
//   1 - змейка, один show() за loop без повторов (так Matrix выводила раньше)
//   2 - то же, но оборванный кадр сразу отправляется повторно (как Matrix::show())
// Команды в Serial: p, 1, 2 - запустить этап отдельно, a - всё сначала.
//
// Тест видит только обрывы на стороне ESP. Если потерь нет, а на панели кадры
// всё равно портятся, ищите причину в питании, общей земле или уровне 3.3 В на DIN.

// Те же настройки, что в Matrix.h. Должны стоять до FastLED.h.
#define FASTLED_ALLOW_INTERRUPTS 0
#define FASTLED_INTERRUPT_RETRY_COUNT 0
#define FASTLED_DEBUG_COUNT_FRAME_RETRIES

#include <Arduino.h>
#include <FastLED.h>
#include <EffectSnake/EffectSnake.h>

static constexpr uint8_t PANEL_PIN = D6;
static constexpr int PANEL_SIZE = 16;
static constexpr int PANEL_LEDS = PANEL_SIZE * PANEL_SIZE;
static constexpr uint32_t FRAMES_PER_STAGE = 100;
static constexpr int MAX_ATTEMPTS = 10;          // этап 2: попыток на один кадр
static constexpr uint16_t RESET_US = 300;        // пауза, чтобы диоды сбросили обрывок кадра
static constexpr uint16_t PIXEL_DELAY = 30;      // мс на клетку в этапе p

enum class Stage : uint8_t { PANEL, NO_RETRY, RETRY };

struct Stats {
    uint32_t frames;        // новых кадров от эффекта
    uint32_t firstTry;      // переданы целиком с первой попытки
    uint32_t late;          // переданы, но не с первой попытки
    uint32_t lost;          // ни разу не переданы целиком до следующего кадра
    uint32_t shows;         // всего вызовов show()
    uint32_t aborted;       // из них оборвано
    uint32_t updateSumMs;   // время расчёта новых кадров (в основном модель)
    uint32_t updateMaxMs;
    uint32_t maxLateMs;     // наибольшая задержка появления кадра
};

static CRGB leds[PANEL_LEDS];
static CRGB previous[PANEL_LEDS];
static EffectSnake snake;

static Stage stage = Stage::PANEL;
static bool autoRun = true;
static int panelCell = 0;

static Stats stats;
static bool framePending = false;    // текущий кадр ещё не передан целиком
static uint32_t frameAttempts = 0;
static uint32_t frameReadyAt = 0;

// true - кадр передан до последнего диода
static bool showOnce() {
    const uint32_t before = _frame_cnt;
    FastLED.show();
    stats.shows++;
    if (_frame_cnt != before) return true;
    stats.aborted++;
    return false;
}

static bool showFrame() {
    const int attempts = stage == Stage::NO_RETRY ? 1 : MAX_ATTEMPTS;
    for (int i = 0; i < attempts; i++) {
        if (i > 0) delayMicroseconds(RESET_US);
        frameAttempts++;
        if (showOnce()) return true;
    }
    return false;
}

static void frameStarted(uint32_t updateMs) {
    if (framePending) {
        stats.lost++;
        Serial.printf("  кадр %u ПОТЕРЯН, попыток: %u\n", stats.frames, frameAttempts);
    }
    stats.frames++;
    stats.updateSumMs += updateMs;
    if (updateMs > stats.updateMaxMs) stats.updateMaxMs = updateMs;
    framePending = true;
    frameAttempts = 0;
    frameReadyAt = millis();
}

static void frameShown() {
    if (!framePending) return;       // повторный вывод уже показанного кадра
    framePending = false;
    if (frameAttempts == 1) {
        stats.firstTry++;
        return;
    }
    stats.late++;
    const uint32_t lateMs = millis() - frameReadyAt;
    if (lateMs > stats.maxLateMs) stats.maxLateMs = lateMs;
}

static void printStats() {
    Serial.printf("Кадров: %u, с первой попытки: %u, с задержкой: %u, потеряно: %u\n",
                  stats.frames, stats.firstTry, stats.late, stats.lost);
    Serial.printf("show(): %u, оборвано: %u; макс. задержка кадра: %u мс\n",
                  stats.shows, stats.aborted, stats.maxLateMs);
    Serial.printf("Расчёт кадра: среднее %u мс, макс. %u мс\n",
                  stats.frames ? stats.updateSumMs / stats.frames : 0, stats.updateMaxMs);
    Serial.println(stats.lost == 0 ? "ИТОГ: OK, все кадры переданы"
                                   : "ИТОГ: FAIL, часть кадров не дошла до панели");
}

static void startStage(Stage next) {
    stage = next;
    stats = Stats();
    framePending = false;
    switch (stage) {
        case Stage::PANEL:
            panelCell = 0;
            Serial.println("\n[p] Точка: слева направо, сверху вниз, без пропусков");
            break;
        case Stage::NO_RETRY:
            snake.init();
            Serial.println("\n[1] Змейка, без повторов (как было раньше)");
            break;
        case Stage::RETRY:
            snake.init();
            Serial.println("\n[2] Змейка, повтор оборванных кадров");
            break;
    }
}

static void finishStage() {
    if (framePending) stats.lost++;  // последний кадр так и не передан
    framePending = false;
    printStats();
    if (autoRun && stage == Stage::PANEL) {
        startStage(Stage::NO_RETRY);
    } else if (autoRun && stage == Stage::NO_RETRY) {
        startStage(Stage::RETRY);
    } else {
        if (autoRun) Serial.println("\nАвтопрогон окончен. Команды: p, 1, 2, a");
        autoRun = false;
        startStage(stage);           // повторяем текущий этап
    }
}

static void readCommand() {
    if (!Serial.available()) return;
    const char c = Serial.read();
    if (c != 'p' && c != '1' && c != '2' && c != 'a') return;
    autoRun = c == 'a';
    if (c == '1') startStage(Stage::NO_RETRY);
    else if (c == '2') startStage(Stage::RETRY);
    else startStage(Stage::PANEL);
}

static void updatePanel() {
    if (panelCell == PANEL_LEDS) {
        finishStage();
        return;
    }
    fill_solid(leds, PANEL_LEDS, CRGB::Black);
    leds[snake.getPixelNumber(panelCell % PANEL_SIZE, panelCell / PANEL_SIZE, true)] = CRGB::White;
    panelCell++;
    frameStarted(0);
    if (showFrame()) frameShown();
    delay(PIXEL_DELAY);
}

static void updateSnake() {
    memcpy(previous, leds, sizeof(leds));
    const uint32_t start = millis();
    snake.update(leds);
    const uint32_t updateMs = millis() - start;

    if (memcmp(previous, leds, sizeof(leds)) != 0) {
        if (stats.frames >= FRAMES_PER_STAGE) {
            finishStage();
            return;
        }
        frameStarted(updateMs);
    }
    // как в Matrix::playEffect(): вывод идёт в каждом loop, даже если кадр не менялся
    if (showFrame()) frameShown();
}

void setup() {
    Serial.begin(115200);
    Serial.println("\n\nТест эффекта \"Змейка\"");

    FastLED.addLeds<WS2811, PANEL_PIN, GRB>(leds, PANEL_LEDS);
    FastLED.setMaxPowerInVoltsAndMilliamps(5, 2000);
    FastLED.setBrightness(40);
    startStage(Stage::PANEL);
}

void loop() {
    readCommand();
    if (stage == Stage::PANEL) updatePanel();
    else updateSnake();
}
