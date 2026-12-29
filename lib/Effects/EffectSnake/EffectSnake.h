#ifndef EFFECT_SNAKE_H
#define EFFECT_SNAKE_H

#include <EffectBase.h>
#include <Snake.h>
#include <Model.h>

// 1 - печатать в Serial каждый ход (время, модель, голова), 0 - выключить
#ifndef SNAKE_DEBUG
#define SNAKE_DEBUG 1
#endif

// Змейка, которой управляет нейросеть snake_model (Model.c).
class EffectSnake : public EffectBase {
public:
    void init() override;
    void update(CRGB *leds) override;

private:
    enum class Look { NORMAL, DEAD, HIDDEN };

    static int rnd(int n) { return random(n); }

    Snake _game{&EffectSnake::rnd};
    static_assert(Snake::SIZE == 16, "snake_model обучена на поле 16x16");
    float _obs[1][3][16][16]; // наблюдение для модели (~3 КБ)
    float _logits[1][4];

    unsigned long _nextStepTime = 0;
    unsigned long _overTime = 0;
    unsigned long _lastUpdateEnd = 0;
    bool _overShown = false;
    bool _firstUpdate = true;
    unsigned long _modelTime = 0;     // мкс на последний запуск модели

    static constexpr uint16_t STEP_DELAY = 120;        // мс между ходами (не меньше времени работы модели)
    static constexpr uint16_t START_DELAY = 700;       // пауза на стартовой позиции
    static constexpr uint16_t GAME_OVER_DELAY = 2000;  // сколько показывать проигрыш
    static constexpr uint16_t BLINK_PERIOD = 250;      // мигание при проигрыше
    static constexpr uint16_t RESUME_GAP = 300;        // дольше не вызывали update - эффект только что включили
    static constexpr int MAX_STEPS_WITHOUT_FOOD = 500; // защита от зацикливания модели

    static constexpr CRGB HEAD_COLOR = CRGB(0, 255, 0);
    static constexpr CRGB APPLE_COLOR = CRGB(255, 0, 0);
    static constexpr uint8_t BODY_MIN = 70;             // яркость хвоста, голова у тела - 255

    void newGame(unsigned long now);
    int chooseAction();
    void draw(CRGB *leds, Look look);
    int headX() const;   // для отладочного вывода
    int headY() const;
};

#endif
