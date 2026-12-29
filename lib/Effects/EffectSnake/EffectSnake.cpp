#include "EffectSnake.h"

constexpr CRGB EffectSnake::HEAD_COLOR;
constexpr CRGB EffectSnake::APPLE_COLOR;

void EffectSnake::init() {
    newGame(millis());
}

void EffectSnake::newGame(unsigned long now) {
    _game.reset();
    _game.fillObs(_obs);
    _overShown = false;
    _nextStepTime = now + START_DELAY;
}

int EffectSnake::chooseAction() {
    unsigned long t = micros();
    snake_model(_obs, _logits);
    _modelTime = micros() - t;

    int best = 0;
    for (int i = 1; i < 4; i++)
        if (_logits[0][i] > _logits[0][best]) best = i;
    return best;
}

void EffectSnake::update(CRGB *leds) {
    unsigned long now = millis();

    // Эффект только что включили (или вернулись к нему): сначала показываем поле,
    // а модель запускаем со следующего вызова, иначе на время её работы
    // на матрице висит кадр предыдущего эффекта.
    if (_firstUpdate || now - _lastUpdateEnd > RESUME_GAP) {
        _firstUpdate = false;
#if SNAKE_DEBUG
        Serial.print("Snake: show start, t=");
        Serial.println(now);
#endif
        draw(leds, _game.isOver() ? Look::DEAD : Look::NORMAL);
        if (!_game.isOver()) _nextStepTime = now + START_DELAY;
        _lastUpdateEnd = millis();
        return;
    }

    if (_game.isOver()) {
        if (!_overShown) {
            _overShown = true;
            _overTime = now;
            Serial.print("Snake: game over, score ");
            Serial.print(_game.score);
            Serial.print(", steps ");
            Serial.println(_game.steps);
        }
        if (now - _overTime >= GAME_OVER_DELAY) {
            newGame(now);
            draw(leds, Look::NORMAL);
        } else {
            bool on = ((now - _overTime) / BLINK_PERIOD) % 2 == 0;
            draw(leds, on ? Look::DEAD : Look::HIDDEN);
        }
        _lastUpdateEnd = millis();
        return;
    }

    if ((long)(now - _nextStepTime) >= 0) {
        _nextStepTime = now + STEP_DELAY;

        // _obs уже описывает текущее состояние (заполнено после прошлого хода)
        _game.step(chooseAction());
        if (_game.stepsSinceFood > MAX_STEPS_WITHOUT_FOOD) {
            newGame(millis());     // модель зациклилась, начинаем заново
        } else {
            _game.fillObs(_obs);
        }
        draw(leds, Look::NORMAL);
#if SNAKE_DEBUG
        Serial.printf("Snake: t=%lu step=%d model=%lu ms head=%d,%d%s\n",
                      now, _game.steps, _modelTime / 1000,
                      headX(), headY(), _game.isOver() ? " DEAD" : "");
#endif
    }
    _lastUpdateEnd = millis();
}

int EffectSnake::headX() const {
    for (int x = 0; x < WIDTH; x++)
        for (int y = 0; y < HEIGHT; y++)
            if (_game.cell(x, y) == Snake::HEAD) return x;
    return -1;
}

int EffectSnake::headY() const {
    for (int x = 0; x < WIDTH; x++)
        for (int y = 0; y < HEIGHT; y++)
            if (_game.cell(x, y) == Snake::HEAD) return y;
    return -1;
}

void EffectSnake::draw(CRGB *leds, Look look) {
    for (int x = 0; x < WIDTH; x++) {
        for (int y = 0; y < HEIGHT; y++) {
            CRGB color = CRGB::Black;
            switch (_game.cell(x, y)) {
                case Snake::HEAD:
                    if (look == Look::NORMAL) color = HEAD_COLOR;
                    else if (look == Look::DEAD) color = CRGB(255, 0, 0);
                    break;
                case Snake::BODY: {
                    // в _obs[0][0] яркость тела: 1.0 у головы ... 1/n у хвоста
                    uint8_t v = BODY_MIN + (uint8_t)((255 - BODY_MIN) * _obs[0][0][x][y]);
                    if (look == Look::NORMAL) color = CRGB(0, v, 0);
                    else if (look == Look::DEAD) color = CRGB(v, 0, 0);
                    break;
                }
                case Snake::APPLE:
                    color = APPLE_COLOR;
                    break;
                default:
                    break;
            }
            // y в Snake идёт сверху вниз, поэтому flip = true (как в Matrix::drawPixel)
            leds[getPixelNumber(x, y, true)] = color;
        }
    }
}
