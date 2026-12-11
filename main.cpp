#include <cmath>
#include <list>
#include <fstream>
#include <iostream>
#include <functional>
#include <filesystem>
#include <SFML/Graphics.hpp>

const char _DO_NOT_USE = (std::srand(unsigned(std::time(nullptr))), 0);
const float PI = float(std::acos(-1.));

namespace Source {
const sf::Font font("source/msyh.ttc");
const sf::Texture boardExtension("source/boardExtension.png");
const sf::Texture acceleration("source/Acceleration.png");
const sf::Texture freeze("source/slow.png");
const sf::Texture bomb("source/red_cross.png");
const sf::Texture helpPng("source/help.png");
}

inline int quadrant(float angle) {
  return (int(angle / (PI * .5f)) - (angle < 0.f)) & 3;
}

inline float randomAngleInQuadrant(int quadrant) {
  return float(quadrant*90 + 25 + std::rand()%41) * (PI / 180.f);
}

class Board {
  sf::RectangleShape shape;
  float movingRoom, speed, currSpeed = 0.f;
  float startingX, posY;
  sf::Clock clock;
  float lastMoveTime = 0.f;

public:
  Board(float width, float height, float movingRoom, float speed, float posY) :
    shape({width, height}), movingRoom(movingRoom), speed(speed),
    startingX((movingRoom - width) * .5f), posY(posY) {
    shape.setPosition({startingX, posY});
  }
  Board() {}
  ~Board() {}
  inline const sf::RectangleShape* ptrToShape() { return &shape; }
  inline float getPosY() { return posY; }
  inline std::tuple<float, float, float, float> bounds() const {
    sf::Vector2f sizeVec = shape.getSize();
    float pos = shape.getPosition().x;
    return {pos, pos + sizeVec.x, posY, posY + sizeVec.y};
  }
  inline void setMotion(int dir) {
    float currTime = clock.getElapsedTime().asSeconds();
    shape.move({(currTime - lastMoveTime) * currSpeed, 0.f});
    lastMoveTime = currTime;
    float rbound = movingRoom - shape.getSize().x;
    float pos = shape.getPosition().x;
    if (pos < 0.f) {
      shape.setPosition({0.f, posY});
    } else if (pos > rbound) {
      shape.setPosition({rbound, posY});
    }
    currSpeed = speed * dir;
  }
  inline void setSize(float size) {
    float pos = shape.getPosition().x;
    sf::Vector2f currSize = shape.getSize();
    shape.setPosition({
      std::min(
        std::max(pos + (currSize.x - size) * .5f, 0.f), movingRoom - size
      ),
      posY
    });
    shape.setSize({size, currSize.y});
  }
  inline void faster() { speed *= 1.5f; }
  inline void slower() { speed /= 1.5f; }
  inline void freeze() {
    speed /= 5.f;
    shape.setFillColor(sf::Color(255, 255, 255, 160));
  }
  inline void unfreeze() {
    speed *= 5.f;
    shape.setFillColor(sf::Color::White);
  }
  inline void reset() { shape.setPosition({startingX, posY}), setMotion(0); }
};

class Block;
class Drop;
class Ball;

class Grid {
  const float boardSpeed = .50f;
  const float ballSpeeds[6] = {.50f, .52f, .54f, .56f, .58f, .60f};
  unsigned round = 0U;
  static const unsigned maxDifficulty = 3U;
  const int blockValProbs[maxDifficulty + 1U][6] = {{},
    {0, 500, 250, 125, 125},
    {0, 500, 200, 150, 150},
    {0, 500, 150, 130, 120, 100}
  };
  const float buffTime[maxDifficulty + 1U][3] = {
    {}, {30.f, 30.f, .7f}, {25.f, 25.f, 1.0f}, {20.f, 20.f, 1.3f}
  };
  const int buffProbs[maxDifficulty + 1U][5] = {
    {}, {20, 10, 9, 10, 10}, {22, 12, 10, 12, 9}, {25, 14, 11, 15, 8}
  };
  unsigned difficulty;
  unsigned width = 0, height = 0, blockSize = 0, margin = 0;
  unsigned windowWidth, windowHeight;
  Board* board;
  float ballRadius;
  std::list<Ball*> balls;
  unsigned blockLayers = 0;
  std::vector<std::vector<Block*>> blocks;
  unsigned blockCount;
  unsigned statusBarHeight;
  std::list<Drop*> drops;
  sf::Clock clock;
  inline static const float inf = 1e9f;
  float boardExtensionTime = inf, accelerationTime = inf, freezeTime = inf;
  struct BuffInfo {
    const float& time;
    std::function<void()> carryOut, rollBack;
    bool show;
  };
  const BuffInfo buffsInfo[3] = {
    BuffInfo{
      boardExtensionTime,
      [this]() {
        board->setSize(float(windowWidth) / 4.f);
        boardExtensionTime = clock.getElapsedTime().asSeconds();
      },
      [this]() {
        board->setSize(float(windowWidth) / 6.f);
        boardExtensionTime = inf;
      },
      true
    },
    BuffInfo{
      accelerationTime,
      [this]() {
        if (accelerationTime > inf * .5f) {
          board->faster();
        }
        accelerationTime = clock.getElapsedTime().asSeconds();
      },
      [this]() {
        if (accelerationTime < inf * .5f) {
          board->slower();
          accelerationTime = inf;
        }
      },
      true
    },
    BuffInfo{
      freezeTime,
      [this]() {
        if (freezeTime > inf * .5f) {
          board->freeze();
        }
        freezeTime = clock.getElapsedTime().asSeconds();
      },
      [this]() {
        if (freezeTime < inf * .5f) {
          board->unfreeze();
          freezeTime = inf;
        }
      },
      false
    }
  };
  inline void reset();
  void newBlocks();

public:
  Grid(unsigned, unsigned, unsigned, unsigned,
    float, float, unsigned, unsigned, unsigned);
  Grid() {}
  ~Grid() {}
  inline const Board* getBoard() { return board; }
  inline unsigned getWindowWidth() { return windowWidth; }
  inline unsigned getWindowHeight() { return windowHeight; }
  inline unsigned getStatusBarHeight() { return statusBarHeight; }
  inline unsigned getRound() { return round; }
  inline unsigned getBlockCount() { return blockCount; }
  std::vector<std::vector<Block*>::iterator>
  neighborBlocks(unsigned x, unsigned y) {
    static const int dx[] = {0, 1, 1, 1, 0, -1, -1, -1};
    static const int dy[] = {-1, -1, 0, 1, 1, 1, 0, -1};
    std::vector<std::vector<Block*>::iterator> ret;
    for (int k = 0; k < 8; ++k) {
      int x2 = int(x) + dx[k], y2 = int(y) + dy[k];
      if (x2 >= 0 && x2 < int(width) && y2 >= 0 && y2 < int(blockLayers)) {
        ret.push_back(blocks[y2].begin() + x2);
      }
    }
    return ret;
  }
  inline void decrementBlockCount() { --blockCount; }
  inline void hitBlock(unsigned, unsigned);
  inline void bombBlock(unsigned, unsigned);
  inline void addBall(unsigned, unsigned);
  inline void addDrop(unsigned, unsigned, unsigned);
  enum OverlappingState : unsigned {
    NONE = 0U, U = 1U, D = 2U, L = 4U, R = 8U,
    DR = D | R, DL = D | L, UL = U | L, UR = U | R,
    FULL_MASK = U | D | L | R
  };
  inline OverlappingState BlockBallOverlapping(unsigned blockX, unsigned blockY,
      float ballX, float ballY) {
    const float vertexDetectionBound = ballRadius - float(margin)*1.4f;
    const float sideDetectionBound = ballRadius - float(margin);
    const float lbound = float(blockX * blockSize);
    const float ubound = float(blockY * blockSize);
    const float rbound = lbound + blockSize, dbound = ubound + blockSize;
    if (std::hypot(rbound - ballX, dbound - ballY) < vertexDetectionBound) {
      return DR;
    }
    if (std::hypot(lbound - ballX, dbound - ballY) < vertexDetectionBound) {
      return DL;
    }
    if (std::hypot(lbound - ballX, ubound - ballY) < vertexDetectionBound) {
      return UL;
    }
    if (std::hypot(rbound - ballX, ubound - ballY) < vertexDetectionBound) {
      return UR;
    }
    bool xInRange = ballX > lbound && ballX < rbound;
    bool yInRange = ballY > ubound && ballY < dbound;
    bool xInBiggerRange =
      ballX + sideDetectionBound > lbound &&
      ballX - sideDetectionBound < rbound;
    bool yInBiggerRange =
      ballY + sideDetectionBound > ubound &&
      ballY - sideDetectionBound < dbound;
    if ((xInRange && yInBiggerRange) || (yInRange && xInBiggerRange)) {
      float blockCenterX = (lbound + rbound) / 2.f;
      float blockCenterY = (ubound + dbound) / 2.f;
      double polar = std::atan2(ballY - blockCenterY, ballX - blockCenterX);
      return
        (polar >= PI * -.75 && polar <= PI * -.25) ? U :
        (polar >= PI * -.25 && polar <= PI * .25) ? R :
        (polar >= PI * .25 && polar <= PI * .75) ? D :
        L;
    }
    return NONE;
  }
  std::vector<std::pair<std::pair<unsigned, unsigned>, OverlappingState>>
  BlocksOverlappingBall(float, float);
  void drawInWindow(sf::RenderWindow&) const;
  inline bool wait();
  inline bool move();
  inline void setRound(unsigned newRound) { round = newRound; }
  inline void newRound();
  inline void addBuff(unsigned);
  std::vector<std::pair<unsigned, unsigned>> checkBuffs();
  void pause();
  void start();
  inline void esc();
  inline void setDifficulty(unsigned);
};

class Block {
  inline static int probs[5];
  Grid* grid;
  unsigned x, y;
  int val; // 0 ~ 9
  int dropType;
  std::vector<std::vector<Block*>::iterator> blocksToBomb;
  inline static sf::Clock clock;
  float explosionTime;
  inline void beReadyToExplode() {
    if (val >= 0) {
      val = -1;
      explosionTime = clock.getElapsedTime().asSeconds();
    }
  }
  inline void updateGridOnDeath() {
    grid->decrementBlockCount();
    if (dropType == 3) {
      grid->addBall(x, y);
    } else if (dropType >= 0 && dropType < 3) {
      grid->addDrop(x, y, unsigned(dropType));
    }
  }

public:
  static inline void setProbs(const int* arr) {
    std::copy(arr, arr + 5, probs);
  }
  Block(Grid* grid, unsigned x, unsigned y, int val = 0) :
      grid(grid), x(x), y(y), val(val) {
    if (val > 1) {
      dropType = -1;
    } else {
      int randNum = rand() % 100;
      for (dropType = 0; dropType < 5 && randNum >= 0; ++dropType) {
        randNum -= probs[dropType];
      }
      if (randNum < 0) {
        --dropType;
      } else if (dropType == 5) {
        dropType = -1;
      }
      if (dropType == 4) {
        blocksToBomb = grid->neighborBlocks(x, y);
      }
    }
  }
  ~Block() {}
  inline int getType() { return dropType; }
  inline int getVal() { return val; }
  inline void setVal(int value) { val = value; }
  inline void hit() {
    if (dropType == 4) {
      beReadyToExplode();
    } else if (--val == 0) {
      updateGridOnDeath();
    }
  }
  inline void bomb() {
    if (dropType == 4) {
      beReadyToExplode();
    } else {
      val = 0;
      updateGridOnDeath();
    }
  }
  float updateExplosionCountdown() {
    assert(val == -1);
    float ret = 3.f - (clock.getElapsedTime().asSeconds() - explosionTime);
    if (ret < 0.f) {
      val = 0;
      updateGridOnDeath();
      for (const std::vector<Block*>::iterator& it : blocksToBomb) {
        if ((*it)->val > 0) {
          (*it)->bomb();
        }
      }
    }
    return ret;
  }
  static inline void pause() { clock.stop(); }
  static inline void start() { clock.start(); }
};

inline void Grid::hitBlock(unsigned x, unsigned y) { blocks[y][x]->hit(); }
inline void Grid::bombBlock(unsigned x, unsigned y) { blocks[y][x]->bomb(); }

class Drop {
  inline static const float size = 32.f;
  Grid* grid;
  unsigned type;
  sf::Sprite sprite;
  float dir, speed;
  sf::Clock clock;
  float lastMoveTime = 0.f;
  bool paused = false;

public:
  inline static sf::Sprite* const sprites[] = {
    new sf::Sprite(Source::boardExtension),
    new sf::Sprite(Source::acceleration),
    new sf::Sprite(Source::freeze)
  };
  Drop(Grid* grid, const sf::Vector2f& pos,
      unsigned type, float dir, float speed) :
    grid(grid), type(type), sprite(*sprites[type]), dir(dir), speed(speed) {
    sprite.setPosition(pos);
  }
  inline const sf::Sprite* ptrToShape() const { return &sprite; }
  inline bool move() {
    if (paused) {
      return true;
    }
    float currTime = clock.getElapsedTime().asSeconds();
    sprite.move(
      sf::Vector2f(std::cos(dir), std::sin(dir))
      * ((currTime - lastMoveTime) * speed)
    );
    lastMoveTime = currTime;
    sf::Vector2f pos = sprite.getPosition();
    if (pos.y > float(grid->getWindowHeight()) - size*.5f) {
      return false;
    }
    auto [lbound, rbound, ubound, dbound] = grid->getBoard()->bounds();
    if (pos.y > ubound - size && pos.y < dbound &&
        pos.x > lbound - size*.7f && pos.x < rbound - size*.3f) {
      grid->addBuff(type);
      return false;
    }
    return true;
  }
  inline void pause() { paused = true; }
  inline void start() {
    paused = false;
    lastMoveTime = clock.getElapsedTime().asSeconds();
  }
};

std::vector<std::pair<std::pair<unsigned, unsigned>, Grid::OverlappingState>>
Grid::BlocksOverlappingBall(float x, float y) {
  static const int dx[] = {0, 0, 1, 1, 1, 0, -1, -1, -1};
  static const int dy[] = {0, -1, -1, 0, 1, 1, 1, 0, -1};
  std::vector<std::pair<std::pair<unsigned, unsigned>, OverlappingState>> ret;
  const int blockX = int(x / blockSize);
  const int blockY = int(y / blockSize);
  for (int k = 0; k < 9; ++k) {
    int blockX2 = blockX + dx[k], blockY2 = blockY + dy[k];
    if (blockX2 >= 0 && blockX2 < int(width) &&
        blockY2 >= 0 && blockY2 < int(blockLayers) &&
        blocks[blockY2][blockX2]->getVal() != 0) {
      OverlappingState id =
        BlockBallOverlapping(unsigned(blockX2), unsigned(blockY2), x, y);
      if (id != NONE) {
        ret.emplace_back(
          std::make_pair(unsigned(blockX2), unsigned(blockY2)), id
        );
      }
    }
  }
  return ret;
}

class Ball {
protected:
  Grid* grid;
  float radius;
  sf::CircleShape shape;
  float dir, speed;
  sf::Clock clock;
  float lastMoveTime = 0.f;
  bool paused = false;

public:
  Ball(Grid* grid, const sf::Vector2f& pos,
      float radius, float dir, float speed) :
    grid(grid), radius(radius), shape(radius), dir(dir), speed(speed) {
    shape.setPosition(pos - sf::Vector2f(radius, radius));
  }
  virtual ~Ball() {}
  inline const sf::CircleShape* ptrToShape() const { return &shape; }
  inline void setSpeed(float newSpeed) { speed = newSpeed; }
  virtual bool move() {
    if (paused) {
      return true;
    }
    float currTime = clock.getElapsedTime().asSeconds();
    sf::Vector2f step =
      sf::Vector2f(std::cos(dir), std::sin(dir))
      * ((currTime - lastMoveTime) * speed);
    shape.move(step);
    lastMoveTime = currTime;
    sf::Vector2f pos = shape.getPosition();
    std::vector<
      std::pair<std::pair<unsigned, unsigned>, Grid::OverlappingState>
    >
      overlap = grid->BlocksOverlappingBall(pos.x + radius, pos.y + radius);
    if (!overlap.empty()) {
      shape.move(step * -1.1f);
      unsigned mask = 0U;
      for (const auto& temp : overlap) {
        grid->hitBlock(temp.first.first, temp.first.second);
        mask |= temp.second;
      }
      switch (mask) {
        case Grid::OverlappingState::FULL_MASK:
          dir = randomAngleInQuadrant(quadrant(dir + PI));
          break;
        case Grid::OverlappingState::DR: dir = randomAngleInQuadrant(0); break;
        case Grid::OverlappingState::DL: dir = randomAngleInQuadrant(1); break;
        case Grid::OverlappingState::UL: dir = randomAngleInQuadrant(2); break;
        case Grid::OverlappingState::UR: dir = randomAngleInQuadrant(3); break;
        case Grid::OverlappingState::FULL_MASK ^ Grid::OverlappingState::L:
        case Grid::OverlappingState::FULL_MASK ^ Grid::OverlappingState::R:
        case Grid::OverlappingState::L: [[fallthrough]];
        case Grid::OverlappingState::R:
          dir = PI - dir;
          break;
        default: dir = -dir;
      }
    }
    if (pos.y > float(grid->getWindowHeight()) - radius) {
      return false;
    }
    int dirQuadrant = quadrant(dir);
    if (pos.y < -float(grid->getStatusBarHeight()) && dirQuadrant >= 2) {
      dir = -dir, dirQuadrant ^= 3;
    }
    if ((pos.x < 0.f && (dirQuadrant == 1 || dirQuadrant == 2)) ||
        (
          pos.x > float(grid->getWindowWidth()) - radius*2.f &&
          (dirQuadrant == 0 || dirQuadrant == 3)
        )) {
      dir = PI - dir, dirQuadrant ^= 1;
    }
    auto [lbound, rbound, ubound, dbound] = grid->getBoard()->bounds();
    if (pos.y > ubound - radius*2.f && pos.y < dbound) {
      if (dirQuadrant <= 1) {
        if (pos.x > lbound - radius && pos.x < rbound - radius) {
          dir = -dir;
        } else if (pos.x > lbound - radius*1.4f &&
            pos.x < rbound - radius*.6f) {
          dir = randomAngleInQuadrant(dirQuadrant ^ 3);
        }
      }
    }
    return true;
  }
  inline void pause() { paused = true; }
  inline void start() {
    paused = false;
    lastMoveTime = clock.getElapsedTime().asSeconds();
  }
};

class MainBall : public Ball {
public:
  MainBall(Grid* grid, const sf::Vector2f& pos,
      float radius, float dir, float speed) :
    Ball(grid, pos, radius, dir, speed) {}
  ~MainBall() {}
  inline void stay() { lastMoveTime = clock.getElapsedTime().asSeconds(); }
};

class BuffBall : public Ball {
  bool caught = false;
  inline bool drop() {
    float currTime = clock.getElapsedTime().asSeconds();
    sf::Vector2f step =
      sf::Vector2f(std::cos(dir), std::sin(dir))
      * ((currTime - lastMoveTime) * speed);
    shape.move(step);
    lastMoveTime = currTime;
    sf::Vector2f pos = shape.getPosition();
    if (pos.y > float(grid->getWindowHeight()) - radius) {
      return false;
    }
    int dirQuadrant = quadrant(dir);
    if ((pos.x < 0.f && (dirQuadrant == 1 || dirQuadrant == 2)) ||
        (
          pos.x > float(grid->getWindowWidth()) - radius*2.f &&
          (dirQuadrant == 0 || dirQuadrant == 3)
        )) {
      dir = PI - dir, dirQuadrant ^= 1;
    }
    auto [lbound, rbound, ubound, dbound] = grid->getBoard()->bounds();
    if (pos.y > ubound - radius*2.f && pos.y < dbound) {
      if (dirQuadrant <= 1) {
        if (pos.x > lbound - radius && pos.x < rbound - radius) {
          dir = -dir;
          caught = true;
        } else if (pos.x > lbound - radius*1.4f &&
            pos.x < rbound - radius*.6f) {
          dir = randomAngleInQuadrant(dirQuadrant ^ 3);
          caught = true;
        }
      }
    }
    return true;
  }

public:
  BuffBall(Grid* grid, const sf::Vector2f& pos,
      float radius, float dir, float speed) :
    Ball(grid, pos, radius, dir, speed) {
    shape.setFillColor(sf::Color::Blue);
  }
  ~BuffBall() {}
  bool move() { return caught ? Ball::move() : drop(); }
};


inline void Grid::addBall(unsigned blockX, unsigned blockY) {
  balls.push_back(
    new BuffBall(
      this,
      sf::Vector2f(float(blockX) + .5f, float(blockY) + .5f) * float(blockSize),
      ballRadius,
      (rand() & 1) == 1 ? (PI * .3333f) : (PI * .6667f),
      float(windowHeight) * ballSpeeds[difficulty]
    )
  );
}

inline void Grid::addDrop(unsigned blockX, unsigned blockY, unsigned type) {
  drops.push_back(
    new Drop(
      this,
      sf::Vector2f(float(blockX) + .5f, float(blockY) + .5f) * float(blockSize),
      type,
      float((rand() & 1) == 1 ? std::atan(height) : (PI - std::atan(height))),
      float(windowHeight) * ballSpeeds[difficulty]
    )
  );
}

void Grid::newBlocks() {
  const int* probs = blockValProbs[difficulty];
  blockCount = (width - 2U) * blockLayers;
  for (unsigned i = 0; i < blockLayers; ++i) {
    auto& layer = blocks[i];
    delete layer[0], delete layer[width - 1U];
    layer[0] = new Block(this, 0U, i);
    layer[width - 1U] = new Block(this, width - 1U, i);
    for (unsigned j = 1; j < width - 1U; ++j) {
      delete layer[j];
      int val = 1;
      int x = rand() % 1000;
      while (x >= 0) {
        x -= probs[val++];
      }
      layer[j] = new Block(this, j, i, val - 1);
    }
  }
}

Grid::Grid(unsigned width, unsigned height, unsigned blockSize, unsigned margin,
    float boardHeight, float ballRadius, unsigned layers,
    unsigned statusBarHeight, unsigned difficulty) :
  difficulty(difficulty), width(width), height(height),
  blockSize(blockSize), margin(margin),
  windowWidth(width * blockSize), windowHeight(height * blockSize),
  ballRadius(ballRadius), blockLayers(layers),
  blocks(layers, std::vector<Block*>(width)), statusBarHeight(statusBarHeight) {
  float boardPos = float(windowHeight) - float(blockSize)*.5f - boardHeight*.5f;
  board = new Board(
    float(windowWidth) / 6.f,
    boardHeight,
    float(windowWidth),
    float(windowWidth) * boardSpeed,
    boardPos
  );
  balls.push_back(
    new MainBall(
      this,
      {float(windowWidth) * .5f, boardPos - ballRadius},
      ballRadius,
      (rand() & 1) == 1 ? (PI * -.3333f) : (PI * -.6667f),
      float(windowHeight) * ballSpeeds[0]
    )
  );
  Block::setProbs(buffProbs[difficulty]);
  newBlocks();
}

inline void Grid::reset() {
  for (const auto& buff : buffsInfo) {
    (buff.rollBack)();
  }
  for (auto it = drops.begin(); it != drops.end(); it = drops.erase(it)) {
    delete *it;
  }
  for (auto it = balls.begin(); it != balls.end(); it = balls.erase(it)) {
    delete *it;
  }
  board->reset();
  balls.push_back(
    new MainBall(
      this,
      {float(windowWidth) * .5f, board->getPosY() - ballRadius},
      ballRadius,
      (rand() & 1) == 1 ? (PI * -.3333f) : (PI * -.6667f),
      float(windowHeight) * ballSpeeds[round]
    )
  );
}

void Grid::drawInWindow(sf::RenderWindow& window) const {
  static sf::Text valueText(Source::font);
  static sf::Sprite* const bombSymbol = new sf::Sprite(Source::bomb);
  valueText.setFillColor(sf::Color::Black);
  const sf::RenderStates translation(
    sf::Transform().translate({0.f, float(statusBarHeight)})
  );
  window.draw(*board->ptrToShape(), translation);
  for (const Ball* ball : balls) {
    window.draw(*ball->ptrToShape(), translation);
  }
  const sf::Vector2f blockSizeVec(
    float(blockSize - margin*2), float(blockSize - margin*2)
  );
  const sf::Vector2f ballRadiusVec(ballRadius, ballRadius);
  sf::RectangleShape blockShape(blockSizeVec);
  sf::CircleShape ballBuffSymbol(ballRadius);
  ballBuffSymbol.setFillColor(sf::Color::Blue);
  const sf::Vector2f blockDistVec(float(blockSize), 0.f);
  for (unsigned i = 0; i < blockLayers; ++i) {
    const auto& layer = blocks[i];
    blockShape.setPosition({float(margin), float(i*blockSize + margin)});
    valueText.setPosition({28.f, float(i*blockSize + 20U)});
    for (unsigned j = 0; j < width; ++j) {
      int val = layer[j]->getVal();
      if (val != 0) {
        window.draw(blockShape, translation);
        if (val > 1) {
          valueText.setString(std::string(1, char('0' + val)));
          window.draw(valueText, translation);
        } else {
          int type = layer[j]->getType();
          if (type == 4) {
            if (val == -1) {
              if ((int(layer[j]->updateExplosionCountdown() * 2.f) & 1) == 0) {
                bombSymbol->setPosition(
                  valueText.getPosition() + sf::Vector2f(-6.f, 2.f)
                );
                window.draw(*bombSymbol, translation);
              }
            } else {
              bombSymbol->setPosition(
                valueText.getPosition() + sf::Vector2f(-6.f, 2.f)
              );
              window.draw(*bombSymbol, translation);
            }
          } else if (type == 3) {
            ballBuffSymbol.setPosition(
              sf::Vector2f(float(j) + .5f, float(i) + .5f) * float(blockSize)
              - ballRadiusVec
            );
            window.draw(ballBuffSymbol, translation);
          } else if (type >= 0) {
            Drop::sprites[type]->setPosition(
              valueText.getPosition() + sf::Vector2f(-6.f, 2.f)
            );
            window.draw(*Drop::sprites[type], translation);
          }
        }
      }
      blockShape.move(blockDistVec), valueText.move(blockDistVec);
    }
  }
  for (const Drop* drop : drops) {
    window.draw(*drop->ptrToShape(), translation);
  }
}

inline bool Grid::wait() {
  assert(balls.size() == 1U);
  ((MainBall*)(*balls.begin()))->stay();
  return !sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Up);
}

inline bool Grid::move() {
  if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Left)) {
    board->setMotion(-1);
  } else if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Right)) {
    board->setMotion(1);
  } else {
    board->setMotion(0);
  }
  for (auto it = drops.begin(); it != drops.end(); ) {
    if ((*it)->move()) {
      ++it;
    } else {
      delete *it;
      it = drops.erase(it);
    }
  }
  for (auto it = balls.begin(); it != balls.end(); ) {
    if ((*it)->move()) {
      ++it;
    } else {
      delete *it;
      it = balls.erase(it);
    }
  }
  if (balls.empty()) {
    reset();
    return false;
  }
  return true;
}

inline void Grid::newRound() {
  if (round < 5U) {
    ++round;
  }
  float speed = float(windowHeight) * ballSpeeds[round];
  for (Ball* ball : balls) {
    ball->setSpeed(speed);
  }
  newBlocks();
}

inline void Grid::addBuff(unsigned type) { (buffsInfo[type].carryOut)(); }

std::vector<std::pair<unsigned, unsigned>> Grid::checkBuffs() {
  const float* timeLimit = buffTime[difficulty];
  std::vector<std::pair<unsigned, unsigned>> ret;
  for (unsigned i = 0U; i < 3U; ++i) {
    float elapsed = clock.getElapsedTime().asSeconds() - buffsInfo[i].time;
    if (elapsed >= timeLimit[i]) {
      (buffsInfo[i].rollBack)();
    } else if (elapsed > 0.f && buffsInfo[i].show == true) {
      ret.emplace_back(i, unsigned(timeLimit[i] + .5f - elapsed));
    }
  }
  return ret;
}

void Grid::pause() {
  for (Drop* drop : drops) {
    drop->pause();
  }
  for (Ball* ball : balls) {
    ball->pause();
  }
  Block::pause();
  clock.stop();
}

void Grid::start() {
  for (Drop* drop : drops) {
    drop->start();
  }
  for (Ball* ball : balls) {
    ball->start();
  }
  Block::start();
  clock.start();
}

inline void Grid::esc() {
  reset();
  blockCount = (width - 2U) * blockLayers;
  round = 0;
  (*balls.begin())->setSpeed(float(windowHeight) * ballSpeeds[0]);
  newBlocks();
}

inline void Grid::setDifficulty(unsigned x) {
  difficulty = x;
  Block::setProbs(buffProbs[x]);
  newBlocks();
}

class Game {
  Grid grid;
  unsigned score = 0, lives = 3;
  enum State { WAITING, MOVING, OVER } state = WAITING;
  unsigned fullBlockCount, lastBlockCount;

public:
  Game(unsigned width, unsigned height, unsigned blockSize, unsigned margin,
      float boardHeight, float ballRadius, unsigned layers,
      unsigned statusBarHeight, unsigned difficulty) :
    grid(width, height, blockSize, margin,
      boardHeight, ballRadius, layers, statusBarHeight, difficulty),
    fullBlockCount(grid.getBlockCount()), lastBlockCount(fullBlockCount)
  {}
  inline void setDifficulty(unsigned difficulty) {
    grid.setDifficulty(difficulty);
  }
  inline void pause() { grid.pause(); }
  inline void start() { grid.start(); }
  inline void esc() {
    grid.esc();
    score = 0, lives = 3;
    state = WAITING;
    lastBlockCount = fullBlockCount;
  }
  struct SaveData {
    unsigned round, score, lives;
  };
  inline SaveData save() { return {grid.getRound(), score, lives - 1U}; }
  inline void
  load(unsigned savedRound, unsigned savedScore, unsigned savedLives) {
    grid.setRound(savedRound + 1U);
    score = savedScore, lives = savedLives;
  }
  struct Status {
    const Grid* grid;
    unsigned score, lives;
    std::vector<std::pair<unsigned, unsigned>> buffs;
  };
  inline Status update() {
    if (state == WAITING) {
      if (!grid.wait()) {
        state = MOVING;
      }
    } else if (state == MOVING) {
      if (!grid.move()) {
        if (--lives == 0U) {
          state = OVER;
        } else {
          state = WAITING;
        }
      }
    }
    if (state == OVER) {
      return {&grid, score, 0U, std::vector<std::pair<unsigned, unsigned>>()};
    }
    unsigned currBlockCount = grid.getBlockCount();
    if (lastBlockCount > currBlockCount) {
      score += (lastBlockCount - currBlockCount) * 25U;
    }
    lastBlockCount = currBlockCount;
    if (!currBlockCount) {
      grid.newRound();
      lastBlockCount = fullBlockCount;
    }
    return {&grid, score, lives, grid.checkBuffs()};
  }
};

class GameSystem {
  static const int width = 900, height = 980;
  inline static GameSystem* instance = nullptr;
  GameSystem(); // Make GameSystem a singleton.
  int size = 100, fps = 60, difficulty = 3, volumn = 100;
  inline void update() {
    std::ofstream outfile;
    outfile.open("config", std::ios::out | std::ios::trunc);
    outfile << size << ' ' << fps << ' ' << difficulty << ' ' << volumn;
    window.setSize({
      unsigned(width * size / 100), unsigned(height * size / 100)
    });
    window.setFramerateLimit(fps);
    outfile.close();
  }
  class GUI {
  public:
    virtual void draw() = 0;
    virtual void up() {}
    virtual void down() {}
    virtual void left() {}
    virtual void right() {}
    virtual unsigned enter() { return 0U; }
  };
  template <unsigned N> class RectangleMenu;
  class TitleUI;
  class OptionsUI;
  class HelpUI;
  class SaveLoad;
  class SaveUI;
  class LoadUI;
  class PauseUI;
  class MainGUI;

public:
  sf::RenderWindow window;
  enum State { TITLE, MAIN, OPTIONS, HELP, SAVE, LOAD, PAUSE } state = TITLE;
  GUI* UI[7];
  static inline void work();
};

template <unsigned N>
class GameSystem::RectangleMenu : public GameSystem::GUI {
protected:
  sf::RectangleShape recs[N];
  std::vector<sf::Text> text;
  unsigned focus;

public:
  RectangleMenu(unsigned focus = 0U) :
      text(N, sf::Text(Source::font)), focus(focus) {
    for (auto& x : recs) {
      x.setFillColor(sf::Color::Black), x.setOutlineColor(sf::Color::White);
    }
  }
  virtual void draw() {
    recs[focus].setFillColor(sf::Color::White);
    text[focus].setFillColor(sf::Color::Black);
    instance->window.clear();
    for (const auto& x : recs) {
      instance->window.draw(x);
    }
    for (const auto& x : text) {
      instance->window.draw(x);
    }
    recs[focus].setFillColor(sf::Color::Black);
    text[focus].setFillColor(sf::Color::White);
  };
  void up() { focus = (focus + (N - 1)) % N; }
  void down() { focus = (focus + 1) % N; }
};

class GameSystem::TitleUI : public GameSystem::RectangleMenu<5> {
  sf::RectangleShape titleShape;
  sf::Text title;

public:
  TitleUI() : titleShape({800.f, 200.f}), title(Source::font) {
    for (unsigned i : {0U, 1U, 2U, 3U, 4U}) {
      recs[i].setSize({500.f, 80.f});
      recs[i].setOutlineThickness(6.f);
      recs[i].setPosition({200.f, 130.f*i + 300.f});
    }
    titleShape.setFillColor(sf::Color::Black);
    titleShape.setOutlineColor(sf::Color::White);
    titleShape.setOutlineThickness(10.f);
    titleShape.setPosition({50.f, 50.f});
    const char* str[] = {"Start", "Load", "Options", "Help", "Exit"};
    for (unsigned i : {0U, 1U, 2U, 3U, 4U}) {
      text[i].setCharacterSize(60.f);
      text[i].setString(str[i]);
      text[i].setPosition({220.f, 130.f*i + 300.f});
    }
    title.setCharacterSize(100.f);
    title.setString("Ball Block Board");
    title.setPosition({63.f, 90.f});
  }
  void draw() {
    RectangleMenu<5>::draw();
    instance->window.draw(titleShape);
    instance->window.draw(title);
  }
  unsigned enter() {
    switch (focus) {
      case 0U: instance->state = MAIN; break;
      case 1U: instance->state = LOAD; break;
      case 2U: instance->state = OPTIONS; break;
      case 3U: instance->state = HELP; break;
      case 4U: instance->window.close();
    }
    return focus;
  }
};

class GameSystem::OptionsUI : public GameSystem::RectangleMenu<5> {
  sf::CircleShape cirs[4];
  std::vector<sf::Text>  valText;
  inline void update() {
    valText[0].setString(std::to_string(instance->size) + '%');
    valText[1].setString(std::to_string(instance->fps));
    valText[2].setString(std::to_string(instance->difficulty));
    valText[3].setString(std::to_string(instance->volumn));
  }

public:
  OptionsUI() : RectangleMenu<5>(4U), valText(4, sf::Text(Source::font)) {
    for (unsigned i : {0U, 1U, 2U, 3U}) {
      recs[i].setSize({500.f, 100.f});
      recs[i].setOutlineThickness(6.f);
      recs[i].setPosition({50.f, 200.f*i + 50.f});
    }
    recs[4].setSize({300.f, 100.f});
    recs[4].setOutlineThickness(6.f);
    recs[4].setPosition({300.f, 800.f});
    for (unsigned i : {0U, 1U, 2U, 3U}) {
      cirs[i].setPointCount(3);
      cirs[i].rotate(sf::degrees(30.f));
      cirs[i].setRadius(35.f);
      cirs[i].setPosition({800.f, 200.f*i + 45.f});
    }
    const char* str[] = {"Size", "FpS", "Difficulty", "Volume"};
    for (unsigned i : {0U, 1U, 2U, 3U}) {
      text[i].setCharacterSize(60.f);
      text[i].setString(str[i]);
      text[i].setPosition({80.f, 200.f*i + 50.f + 10.f});
    }
    text[4].setCharacterSize(60.f);
    text[4].setString("Back");
    text[4].setPosition({380.f, 800.f + 10.f});
    for (unsigned i : {0U, 1U, 2U, 3U}) {
      valText[i].setCharacterSize(50.f);
      valText[i].setPosition({620.f, 200.f*i + 70.f});
    }
  }
  void draw() {
    update();
    RectangleMenu<5>::draw();
    for (const auto& x : cirs) {
      instance->window.draw(x);
    }
    for (const auto& x : valText) {
      instance->window.draw(x);
    }
  }
  void left() {
    if (focus == 0U && instance->size > 25) {
      instance->size -= 25;
    } else if (focus == 1U && instance->fps > 10) {
      instance->fps--;
    } else if (focus == 2U && instance->difficulty > 1) {
      instance->difficulty--;
    } else if (focus == 3U && instance->volumn > 0) {
      instance->volumn--;
    }
    instance->update();
  }
  void right() {
    if (focus == 0U && instance->size < 300) {
      instance->size += 25;
    } else if (focus == 1U && instance->fps < 240) {
      instance->fps++;
    } else if (focus == 2U && instance->difficulty < 5) {
      instance->difficulty++;
    } else if (focus == 3U && instance->volumn < 100) {
      instance->volumn++;
    }
    instance->update();
  }
  unsigned enter() {
    if (focus == 4U) {
      instance->state = TITLE;
    }
    return focus;
  }
};

class GameSystem::HelpUI : public GameSystem::GUI {
  sf::Texture texture;
  sf::Sprite sprite;

public:
  HelpUI() : sprite(Source::helpPng) {}
  void draw() { instance->window.clear(), instance->window.draw(sprite); }
};

class GameSystem::SaveLoad : public GameSystem::RectangleMenu<4> {
  void update(int i) {
    std::ifstream f;
    std::string str = std::string("save/save") + char('1' + i) + ".dat";
    f.open(str, std::ios::in);
    if (f.good()) {
      unsigned a, b, c;
      f >> a >> b >> c;
      text[i].setString(
        "Score: " + std::to_string(a) + '\n' +
        "HP: " + std::to_string(b) + '\n' +
        "Round: " + std::to_string(c + 1U)
      );
    } else {
      text[i].setString("\nNone");
    }
    f.close();
  }

public:
  SaveLoad() {
    for (unsigned i : {0U, 1U, 2U}) {
      recs[i].setSize({500.f, 180.f});
      recs[i].setOutlineThickness(6.f);
      recs[i].setPosition({200.f, 250.f*i + 50.f});
    }
    recs[3].setSize({200.f, 100.f});
    recs[3].setOutlineThickness(6.f);
    recs[3].setPosition({350.f, 810.f});
    for (unsigned i : {0U, 1U, 2U}) {
      text[i].setCharacterSize(40.f);
      text[i].setPosition({220.f, 250.f*i + 60.f});
    }
    text[3].setString("Back");
    text[3].setCharacterSize(60.f);
    text[3].setPosition({385.f, 830.f});
  }
  void draw() {
    for (unsigned i : {0U, 1U, 2U}) {
      update(i);
    }
    RectangleMenu<4>::draw();
  }
};

class GameSystem::SaveUI : public GameSystem::SaveLoad {
public:
  unsigned enter() {
    if (focus == 3U) {
      instance->state = PAUSE;
    }
    return focus;
  }
};

class GameSystem::LoadUI : public GameSystem::SaveLoad {
public:
  unsigned enter() {
    if (focus == 3U) {
      instance->state = TITLE;
    }
    return focus;
  }
};

class GameSystem::PauseUI : public GameSystem::RectangleMenu<3> {
public:
  PauseUI() {
    for (unsigned i : {0U, 1U, 2U}) {
      recs[i].setSize({400.f, 100.f});
      recs[i].setOutlineThickness(6.f);
      recs[i].setPosition({250.f, 140.f*i + 300.f});
    }
    const char* str[] = {"Back", "Save", "Title"};
    for (unsigned i : {0U, 1U, 2U}) {
      text[i].setCharacterSize(60.f);
      text[i].setString(str[i]);
      text[i].setPosition({385.f, 140.f*i + 320.f});
    }
  }
  unsigned enter() {
    switch (focus) {
      case 0U: instance->state = MAIN; break;
      case 1U: instance->state = SAVE; break;
      case 2U: instance->state = TITLE;
    }
    return focus;
  }
};

class GameSystem::MainGUI {
  sf::RenderWindow& window;
  Game* game;
  bool renderGameStatus(const Game::Status& status) {
    static sf::CircleShape ballSymbol(15.f);
    static sf::Text text30(Source::font), text20(Source::font, "", 20);
    window.clear();
    if (status.lives == 0U) {
      std::string str = u8"游戏结束！你的得分：" + std::to_string(status.score);
      text30.setString(sf::String::fromUtf8(str.begin(), str.end()));
      text30.setPosition({300.f, 400.f});
      window.draw(text30);
      window.display();
      return false;
    }
    status.grid->drawInWindow(window);
    text30.setString(std::to_string(status.score));
    text30.setPosition({10.f, 10.f});
    window.draw(text30);
    ballSymbol.setPosition({float(window.getSize().x) - 40.f, 10.f});
    ballSymbol.setFillColor(sf::Color::White);
    for (unsigned i = 1U; i <= 3U; ++i) {
      window.draw(ballSymbol);
      ballSymbol.move({-35.f, 0.f});
      if (i == status.lives) {
        ballSymbol.setFillColor(sf::Color::Black);
        ballSymbol.setOutlineThickness(-3.f);
        ballSymbol.setOutlineColor(sf::Color::White);
      }
    }
    float bottomBar = float(window.getSize().y) - 32.f;
    const std::vector<std::pair<unsigned, unsigned>>& buffs = status.buffs;
    for (std::size_t i = 0; i < buffs.size(); ++i) {
      sf::Sprite* sprite = Drop::sprites[buffs[i].first];
      sprite->setPosition({float(i*100 + 5), bottomBar});
      text20.setString(std::to_string(buffs[i].second));
      text20.setPosition({float(i*100 + 45), bottomBar});
      window.draw(*sprite), window.draw(text20);
    }
    window.display();
    return true;
  }
  void save(unsigned i) {
    std::filesystem::path dirPath = "save";
    if (!std::filesystem::exists(dirPath) ||
        !std::filesystem::is_directory(dirPath)) {
      std::filesystem::create_directory(dirPath);
    }
    std::ofstream f;
    std::string str = std::string("save/save") + char('1' + i) + ".dat";
    f.open(str, std::ios::out | std::ios::trunc);
    Game::SaveData dat = game->save();
    f << dat.score << ' ' << dat.lives << ' ' << dat.round << std::endl;
    f.close();
  }
  void load(unsigned i) {
    std::ifstream f;
    std::string str = std::string("save/save") + char('1' + i) + ".dat";
    f.open(str, std::ios::in);
    if (f.good()) {
      unsigned score, lives, round;
      f >> score >> lives >> round;
      game->load(round, score, lives);
    }
    f.close();
  }
  bool safeKeyPressedCheck(sf::Keyboard::Key key) {
    if (!sf::Keyboard::isKeyPressed(key)) {
      return false;
    }
    while (sf::Keyboard::isKeyPressed(key)) ;
    return true;
  }

public:
  MainGUI(unsigned width, unsigned height,
      unsigned blockSize, unsigned margin, float boardHeight,
      float ballRadius, unsigned layers, unsigned statusBarHeight) :
    window(instance->window),
    game(new Game(width, height, blockSize, margin,
      boardHeight, ballRadius, layers, statusBarHeight, instance->difficulty))
  {
    window.setFramerateLimit(60);
  }
  void work() {
    bool anyKeyToContinue = false;
    while (window.isOpen()) {
      while (const std::optional event = window.pollEvent()) {
        if (event->is<sf::Event::Closed>()) {
          window.close();
        } else if (anyKeyToContinue && event->is<sf::Event::KeyPressed>()) {
          anyKeyToContinue = false;
          if (instance->state == MAIN) {
            game->esc();
          }
          instance->state = TITLE;
        }
      }
      State nowState = instance->state;
      GUI* UI = instance->UI[nowState];
      if (UI == nullptr) {
        if (safeKeyPressedCheck(sf::Keyboard::Key::Escape)) {
          game->pause();
          instance->state = PAUSE;
        } else {
          anyKeyToContinue = !renderGameStatus(game->update());
        }
      } else {
        UI->draw();
        if (safeKeyPressedCheck(sf::Keyboard::Key::Up)) {
          UI->up();
        } else if (safeKeyPressedCheck(sf::Keyboard::Key::Down)) {
          UI->down();
        } else if (safeKeyPressedCheck(sf::Keyboard::Key::Left)) {
          UI->left();
        } else if (safeKeyPressedCheck(sf::Keyboard::Key::Right)) {
          UI->right();
        } else if (safeKeyPressedCheck(sf::Keyboard::Key::Enter)) {
          if (nowState == SAVE) {
            unsigned focus = UI->enter();
            if (focus <= 2U) {
              save(focus);
            }
          } else if (nowState == LOAD) {
            unsigned focus = UI->enter();
            if (focus <= 2U) {
              load(focus);
            }
          } else {
            UI->enter();
          }
        }
      }
      if (nowState == OPTIONS) {
        game->setDifficulty(instance->difficulty);
      } else if (nowState == HELP) {
        anyKeyToContinue = true;
      }
      if (nowState == PAUSE) {
        if (instance->state == TITLE) {
          game->esc();
          game->start();
        } else if (instance->state == MAIN) {
          game->start();
        } else {
          window.display();
        }
      } else if (instance->state != MAIN) {
        window.display();
      }
    }
  }
};

GameSystem::GameSystem() :
  window(sf::VideoMode({width, height}),
    "Ball Block Board", sf::Style::Titlebar | sf::Style::Close),
  UI{new TitleUI(), nullptr, new OptionsUI(),
    new HelpUI(), new SaveUI(), new LoadUI(), new PauseUI()}
{
  std::ifstream infile;
  infile.open("config", std::ios::in);
  if (infile.good()) {
    infile >> size >> fps >> difficulty >> volumn;
    size /= 25, size = size < 1 ? 1 : size > 12 ? 12 : size, size *= 25;
    fps = fps < 10 ? 10 : fps > 240 ? 240 : fps;
    difficulty = difficulty < 1 ? 1 : difficulty > 5 ? 5 : difficulty;
    volumn = volumn < 0 ? 0 : volumn > 100 ? 100 : volumn;
    infile.close();
  }
  update();
  window.setPosition({0, 0});
}

inline void GameSystem::work() { // static
  assert(instance == nullptr);
  instance = new GameSystem();
  MainGUI(12, 12, 75, 2, 6.f, 15.f, 4, 80).work();
}

int main() {
  GameSystem::work();
  return 0;
}
