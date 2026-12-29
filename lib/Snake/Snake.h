// Змейка 16x16 для ESP8266 и ПК. Правила и наблюдение как в snake_gym.py
// (obs_mode="grid", grid_size=16). Без динамической памяти, ~550 байт RAM.
#pragma once
#include <stdint.h>
#include <string.h>

class Snake {
public:
    static const int SIZE = 16;
    static const int CELLS = SIZE * SIZE;

    enum Cell : uint8_t { EMPTY = 0, BODY = 1, HEAD = 2, APPLE = 3 };

    int score;             // съедено яблок
    int steps;             // ходов с начала игры
    int stepsSinceFood;    // ходов после последнего яблока

    // rnd(n) возвращает случайное целое от 0 до n-1
    explicit Snake(int (*rnd)(int n)) : rnd_(rnd) { reset(); }

    void reset() {
        memset(used_, 0, sizeof(used_));
        const int c = SIZE / 2;
        head_ = 0;
        length_ = 0;
        pushHead(c, c + 2);
        pushHead(c, c + 1);
        pushHead(c, c);
        apple_ = pack(c, c - 2);
        dx_ = 0;
        dy_ = -1;
        score = steps = stepsSinceFood = 0;
        over_ = false;
    }

    // 0 влево, 1 вверх, 2 вправо, 3 вниз. Возвращает true, если игра окончена.
    bool step(int action) {
        if (over_) return true;
        steps++;
        stepsSinceFood++;

        static const int8_t DX[4] = {-1, 0, 1, 0};
        static const int8_t DY[4] = {0, -1, 0, 1};
        if (action >= 0 && action < 4 &&
            !(DX[action] == -dx_ && DY[action] == -dy_)) {   // разворот запрещён
            dx_ = DX[action];
            dy_ = DY[action];
        }

        const int x = headX() + dx_, y = headY() + dy_;
        if (x < 0 || x >= SIZE || y < 0 || y >= SIZE || used_[pack(x, y)])
            return over_ = true;

        if (pack(x, y) == apple_) {
            pushHead(x, y);
            score++;
            stepsSinceFood = 0;
            if (length_ == CELLS) return over_ = true;       // поле заполнено, победа
            spawnApple();
        } else {
            popTail();
            pushHead(x, y);
        }
        return false;
    }

    // Наблюдение для модели: [0] тело (голова 1.0 ... хвост 1/n), [1] голова, [2] яблоко
    void fillObs(float obs[1][3][SIZE][SIZE]) const {
        memset(obs, 0, sizeof(float) * 3 * CELLS);
        for (int i = 0; i < length_; i++) {
            const uint8_t p = segment(i);
            obs[0][0][p >> 4][p & 15] = (float)(length_ - i) / (float)length_;
        }
        obs[0][1][headX()][headY()] = 1.0f;
        obs[0][2][apple_ >> 4][apple_ & 15] = 1.0f;
    }

    // Что лежит в клетке, для отрисовки. x - столбец слева направо, y - строка сверху вниз.
    Cell cell(int x, int y) const {
        const uint8_t p = pack(x, y);
        if (p == segment(0)) return HEAD;
        if (used_[p]) return BODY;
        return p == apple_ ? APPLE : EMPTY;
    }

    int length() const { return length_; }
    bool isOver() const { return over_; }

private:
    int (*rnd_)(int);
    uint8_t body_[CELLS];      // кольцевой буфер, клетка = x * 16 + y
    bool used_[CELLS];         // занята ли клетка телом
    uint8_t head_;             // индекс головы; uint8_t сам переходит через 255 -> 0
    int length_;
    uint8_t apple_;
    int8_t dx_, dy_;
    bool over_;

    static uint8_t pack(int x, int y) { return (uint8_t)(x * SIZE + y); }
    uint8_t segment(int i) const { return body_[(uint8_t)(head_ - i)]; }   // 0 - голова
    int headX() const { return segment(0) >> 4; }
    int headY() const { return segment(0) & 15; }

    void pushHead(int x, int y) {
        body_[++head_] = pack(x, y);
        used_[pack(x, y)] = true;
        length_++;
    }

    void popTail() {
        used_[segment(length_ - 1)] = false;
        length_--;
    }

    void spawnApple() {
        do {
            const int x = rnd_(SIZE);
            const int y = rnd_(SIZE);
            apple_ = pack(x, y);
        } while (used_[apple_]);
    }
};