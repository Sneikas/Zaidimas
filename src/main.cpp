#include <SFML/Graphics.hpp>
#include <SFML/Audio.hpp>
#include <iostream>
#include <vector>
#include <cmath>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <algorithm>
#include <functional>
#include <memory>
#include <deque>

using namespace sf;

// ================================================================
//  KONSTANTOS
// ================================================================
const int W = 1920;
const int H = 1080;
const float GRAVITY = 0.38f;
const float JUMP_FORCE = -14.5f;
const float DOUBLE_JUMP_F = -12.0f;
const float DASH_SPEED = 22.0f;
const float DASH_DURATION = 0.18f;
const float COYOTE_TIME = 0.12f;
const float JUMP_BUFFER = 0.10f;

// ================================================================
//  ENUM / BÜSENOS
// ================================================================
enum GameState { MENU, PLAYING, PAUSED, DEATH_SCREEN, LEVEL_CLEAR };
enum QuestStage { NONE, NOT_ACCEPTED, GO_PICKUP, GO_DELIVER };
enum WeaponType { PISTOL, SHOTGUN, SNIPER };

GameState  gameState = MENU;
QuestStage boltQuest = NONE;
WeaponType currentWeapon = PISTOL;

int   currentLevel = 1;
int   enemiesDefeated = 0;
int   lives = 3;
int   score = 0;
float playerSpeed = 7.5f;
bool  hardcoreMode = false;
bool  canFinish = false;
bool  showPhone = false;
bool  hasStolenItem = false;

float pAnim = 0;
float sunPulse = 0;
float screenShakeTimer = 0.f;
float screenShakeMagnitude = 0.f;
float deathTimer = 0.f;
float levelClearTimer = 0.f;
float totalTime = 0.f;
float bestNormal = 9999.f;
float bestHardcore = 9999.f;

float hudHeartPulse = 0.f;
float hudLevelGlow = 0.f;
float questBannerTimer = 0.f;
float timerFlash = 0.f;
float comboTimer = 0.f;
int   comboCount = 0;

// Dash state
bool  dashAvailable = true;
bool  isDashing = false;
float dashTimer = 0.f;
float dashDir = 1.f;
float dashCooldown = 0.f;

// Double jump
bool  hasDoubleJump = true;

// Coyote / jump buffer
float coyoteTimer = 0.f;
bool  wasOnGround = false;
float jumpBufferTimer = 0.f;

// Hit-stop
float hitStopTimer = 0.f;

// Player trail
struct TrailPoint { Vector2f pos; float alpha; };
std::deque<TrailPoint> playerTrail;

// Shotgun ammo
int shotgunAmmo = 6;
float weaponSwitchAnim = 0.f;

Clock gameTimer;

// ================================================================
//  PAGALBINĖS
// ================================================================
std::string floatToStr(float v, int d = 0) {
    std::ostringstream ss; ss << std::fixed << std::setprecision(d) << v; return ss.str();
}
void showQuestBanner(const std::string& msg, float dur = 3.5f);
std::string questBannerText = "";

void showQuestBanner(const std::string& msg, float dur) {
    questBannerText = msg; questBannerTimer = dur;
}
void triggerScreenShake(float mag, float dur) {
    if (mag > screenShakeMagnitude) { screenShakeMagnitude = mag; screenShakeTimer = dur; }
}
void triggerHitStop(float dur) { hitStopTimer = std::max(hitStopTimer, dur); }

void loadScores() {
    std::ifstream f("top.txt");
    if (f.is_open()) { f >> bestNormal >> bestHardcore; f.close(); }
}
void saveScore(float t) {
    if (hardcoreMode) { if (t < bestHardcore) bestHardcore = t; }
    else { if (t < bestNormal)   bestNormal = t; }
    std::ofstream f("top.txt");
    if (f.is_open()) { f << bestNormal << " " << bestHardcore; f.close(); }
}

// ================================================================
//  STRUKTŪROS  (išlaikytos + naujos)
// ================================================================

// ---- GRIŪVANČIOS PLATFORMOS (unchanged) ----
struct CrumblingPlatform {
    RectangleShape shape;
    float baseX, baseY, standTimer, fallTimer, respawnTimer, shakeAmt;
    bool  falling, gone;
    Color originalColor;

    CrumblingPlatform(float x, float y, float w, Color c = Color(160, 100, 60)) {
        baseX = x; baseY = y;
        shape.setSize(Vector2f(w, 20)); shape.setPosition(x, y);
        shape.setFillColor(c); shape.setOutlineThickness(2);
        shape.setOutlineColor(Color(210, 150, 90)); originalColor = c;
        standTimer = 0; fallTimer = 0.4f; falling = false; gone = false;
        respawnTimer = 3.5f; shakeAmt = 0;
    }
    bool playerOn(const Sprite& p, float dy) const {
        if (gone) return false;
        FloatRect pb = p.getGlobalBounds(), sb = shape.getGlobalBounds();
        return pb.intersects(sb) && dy >= 0 && p.getPosition().y < shape.getPosition().y + 24;
    }
    void update(float dt, bool isOn) {
        if (gone) {
            respawnTimer -= dt;
            if (respawnTimer <= 0) { gone = false; falling = false; standTimer = 0; fallTimer = 0.4f; respawnTimer = 3.5f; shakeAmt = 0; shape.setFillColor(originalColor); shape.setPosition(baseX, baseY); }
            return;
        }
        if (isOn && !falling) {
            standTimer += dt;
            if (standTimer > 0.6f) {
                shakeAmt = sin(standTimer * 45.f) * 4.f;
                float t = std::min((standTimer - 0.6f) / 0.6f, 1.f);
                shape.setFillColor(Color((Uint8)(originalColor.r + t * (220 - originalColor.r)), (Uint8)(originalColor.g * (1 - t)), (Uint8)(originalColor.b * (1 - t))));
            }
            if (standTimer > 1.2f) { falling = true; standTimer = 0; }
        }
        else if (!isOn && !falling) {
            standTimer = std::max(0.f, standTimer - dt * 1.5f);
            if (standTimer <= 0) { shakeAmt = 0; shape.setFillColor(originalColor); }
        }
        if (falling) {
            fallTimer -= dt; shakeAmt = sin(fallTimer * 80.f) * 7.f;
            float ratio = std::max(0.f, fallTimer / 0.4f);
            shape.setFillColor(Color((Uint8)(200 * ratio), 20, 20, (Uint8)(255 * ratio)));
            if (fallTimer <= 0) { gone = true; respawnTimer = 3.5f; }
        }
        shape.setPosition(baseX + shakeAmt, baseY);
    }
    void draw(RenderWindow& app) const {
        if (gone) return;
        app.draw(shape);
        if (falling) {
            float w = shape.getSize().x;
            for (int i = 1;i <= 3;i++) {
                RectangleShape crack(Vector2f(2, 20));
                crack.setPosition(baseX + shakeAmt + (w / 4.f) * i, baseY);
                crack.setFillColor(Color(255, 80, 30, 200)); app.draw(crack);
            }
        }
        if (!falling && shakeAmt != 0) {
            RectangleShape glow = shape; glow.setFillColor(Color(255, 100, 30, 60));
            glow.setSize(Vector2f(shape.getSize().x + 6, 24));
            glow.setPosition(baseX + shakeAmt - 3, baseY - 2); app.draw(glow);
        }
    }
};

// ---- AUTOMOBILIS (unchanged) ----
struct Car {
    RectangleShape body, roof;
    CircleShape wheelFL, wheelFR;
    RectangleShape lightF, lightB;
    float speed, leftLimit, rightLimit;
    Color bodyColor;
    Car(float x, float y, float spd, float left, float right, Color col) {
        speed = spd; leftLimit = left; rightLimit = right; bodyColor = col;
        body.setSize(Vector2f(170, 52)); body.setPosition(x, y); body.setFillColor(col);
        body.setOutlineThickness(2); body.setOutlineColor(Color((Uint8)(col.r * .5f), (Uint8)(col.g * .5f), (Uint8)(col.b * .5f)));
        roof.setSize(Vector2f(100, 38)); roof.setPosition(x + 35, y - 36);
        roof.setFillColor(Color((Uint8)(col.r * .55f), (Uint8)(col.g * .55f), (Uint8)(col.b * .55f)));
        roof.setOutlineThickness(1); roof.setOutlineColor(Color(0, 0, 0, 120));
        wheelFL.setRadius(22.f); wheelFL.setOrigin(22, 22); wheelFL.setFillColor(Color(25, 25, 25));
        wheelFL.setOutlineThickness(3); wheelFL.setOutlineColor(Color(180, 180, 180));
        wheelFL.setPosition(x + 35, y + 50); wheelFR = wheelFL; wheelFR.setPosition(x + 135, y + 50);
        lightF.setSize(Vector2f(10, 14)); lightF.setPosition(x + 162, y + 15); lightF.setFillColor(Color(255, 255, 200, 220));
        lightB.setSize(Vector2f(8, 14));  lightB.setPosition(x + 2, y + 15);   lightB.setFillColor(Color(220, 30, 30, 200));
    }
    void update(float dt) {
        float move = speed * dt * 60.f;
        body.move(move, 0); roof.move(move, 0); wheelFL.move(move, 0); wheelFR.move(move, 0); lightF.move(move, 0); lightB.move(move, 0);
        wheelFL.rotate(speed * dt * 60.f * 1.8f); wheelFR.rotate(speed * dt * 60.f * 1.8f);
        float bx = body.getPosition().x;
        if (bx<leftLimit || bx>rightLimit) speed = -speed;
    }
    FloatRect getBounds() const { return body.getGlobalBounds(); }
    void draw(RenderWindow& app) const {
        app.draw(body); app.draw(roof);
        RectangleShape win(Vector2f(60, 26));
        win.setPosition(roof.getPosition().x + 18, roof.getPosition().y + 6);
        win.setFillColor(Color(160, 220, 255, 180)); win.setOutlineThickness(1); win.setOutlineColor(Color(100, 160, 200, 120)); app.draw(win);
        CircleShape hub(8.f); hub.setOrigin(8, 8); hub.setFillColor(Color(200, 200, 200));
        CircleShape hub2 = hub; hub.setPosition(wheelFL.getPosition()); hub2.setPosition(wheelFR.getPosition());
        app.draw(wheelFL); app.draw(hub); app.draw(wheelFR); app.draw(hub2);
        app.draw(lightF); app.draw(lightB);
    }
};

// ---- KAIMYNO SNARYDIS (unchanged) ----
struct ThrowProjectile {
    CircleShape shape; Vector2f vel; float lifetime; bool active;
    ThrowProjectile(Vector2f pos, Vector2f vel_) {
        shape.setRadius(8.f); shape.setOrigin(8, 8); shape.setPosition(pos);
        shape.setFillColor(Color(180, 140, 80)); shape.setOutlineThickness(1);
        shape.setOutlineColor(Color(120, 90, 40)); vel = vel_; lifetime = 3.f; active = true;
    }
    void update(float dt) {
        if (!active) return;
        vel.y += 0.4f; shape.move(vel * dt * 60.f); shape.rotate(vel.x * 3.f);
        lifetime -= dt;
        if (lifetime <= 0 || shape.getPosition().y > 1100) active = false;
    }
    FloatRect getBounds() const { return shape.getGlobalBounds(); }
};

// ---- KAIMYNAS (unchanged) ----
struct ThrowingNeighbor {
    float x, y, throwTimer, throwInterval, animAngle;
    ThrowingNeighbor(float px, float py, float inv) :x(px), y(py), throwTimer(0), throwInterval(inv), animAngle(0) {
        throwTimer = (float)(rand() % 100) / 100.f * inv;
    }
    bool update(float dt, float) {
        animAngle = sin(throwTimer * 4.f) * 15.f - 30.f;
        throwTimer += dt;
        if (throwTimer >= throwInterval) { throwTimer = 0; return true; } return false;
    }
    Vector2f getThrowVel(float px, float py) const {
        float dx = px - x, dy = py - y, len = sqrt(dx * dx + dy * dy);
        if (len < 1) return Vector2f(0, -3.f);
        return Vector2f((dx / len) * 3.5f + (float)(rand() % 60 - 30) * .03f, (dy / len) * 2.5f - 3.5f);
    }
    void draw(RenderWindow& app, Font& font) const {
        RectangleShape body(Vector2f(14, 30)); body.setOrigin(7, 0); body.setPosition(x, y); body.setFillColor(Color(180, 130, 90)); app.draw(body);
        CircleShape head(9.f); head.setOrigin(9, 9); head.setPosition(x, y - 10); head.setFillColor(Color(220, 175, 130)); app.draw(head);
        RectangleShape arm(Vector2f(18, 5)); arm.setOrigin(0, 2); arm.setPosition(x + 7, y + 5); arm.setRotation(animAngle); arm.setFillColor(Color(180, 130, 90)); app.draw(arm);
        Text excl; excl.setFont(font); excl.setString("!"); excl.setCharacterSize(18); excl.setPosition(x - 5, y - 38); excl.setFillColor(Color(255, 80, 80, 200)); app.draw(excl);
    }
};

// ---- DALELĖ (patobulinta) ----
struct Particle {
    CircleShape shape; Vector2f vel; float lifetime, maxLifetime, gravity;
    Particle(Vector2f pos, Color col, float speedMult, float grav = 0.05f) {
        float r = (float)(rand() % 6 + 2); shape.setRadius(r); shape.setOrigin(r, r);
        shape.setFillColor(col); shape.setPosition(pos);
        float angle = (float)(rand() % 360) * 3.14159f / 180.f;
        float speed = ((float)(rand() % 30 + 10) / 10.f) * speedMult;
        vel = Vector2f(cos(angle) * speed, sin(angle) * speed - speedMult);
        maxLifetime = (float)(rand() % 10 + 5) / 10.f; lifetime = maxLifetime; gravity = grav;
    }
    void update(float dt) {
        lifetime -= dt; vel.y += gravity; shape.move(vel * dt * 60.f);
        float ratio = std::max(0.f, lifetime / maxLifetime);
        Color c = shape.getFillColor(); c.a = (Uint8)(ratio * 255); shape.setFillColor(c);
        shape.setScale(ratio * ratio, ratio * ratio);
    }
    bool isDead() const { return lifetime <= 0; }
};

// ---- KULKA (patobulinta su ginklo tipais) ----
struct Bullet {
    CircleShape shape; Vector2f vel; bool fromEnemy; WeaponType weapon;
    float lifetime;
    Bullet(Vector2f pos, Vector2f v, bool enemy, WeaponType w = PISTOL) {
        fromEnemy = enemy; weapon = w; lifetime = 3.f;
        float r = enemy ? 6.f : (w == SHOTGUN ? 4.f : w == SNIPER ? 7.f : 5.f);
        shape.setRadius(r); shape.setOrigin(r, r);
        if (enemy) shape.setFillColor(Color(255, 80, 80));
        else if (w == SHOTGUN) shape.setFillColor(Color(255, 140, 40));
        else if (w == SNIPER)  shape.setFillColor(Color(100, 200, 255));
        else                 shape.setFillColor(Color(255, 240, 50));
        if (!enemy) { shape.setOutlineThickness(2); shape.setOutlineColor(Color(255, 180, 0, 180)); }
        shape.setPosition(pos); vel = v;
    }
    void update(float dt) { shape.move(vel); lifetime -= dt; }
    bool dead() const { return lifetime <= 0 || shape.getPosition().y > 1200 || shape.getPosition().y < -200; }
};

// ---- PRIEŠAS (patobulinta su HP ir knockback) ----
struct Enemy {
    Sprite sprite; IntRect rect;
    float animFrame = 0, speed = 3.5f, left, right;
    int type;
    float shootTimer = 0, hurtFlash = 0, knockbackX = 0;
    int hp, maxHp;
    bool isBoss = false;
    float bossPhase2Timer = 0;

    Enemy(Texture& tex, Vector2f pos, float l, float r, int t, bool isFast, int hpVal = 1, bool boss = false) {
        sprite.setTexture(tex); type = t; left = l; right = r; isBoss = boss; hp = hpVal; maxHp = hpVal;
        if (type == 4) {
            rect = IntRect(0, 0, tex.getSize().x, tex.getSize().y);
            sprite.setOrigin(tex.getSize().x / 2.f, tex.getSize().y / 2.f); speed = 3.2f;
        }
        else {
            rect = IntRect(0, 0, 80, 80); sprite.setOrigin(40.f, 40.f);
            speed = isFast ? 5.5f : 3.5f;
        }
        if (boss) { sprite.setScale(2.f, 2.f); speed = 2.0f; }
        sprite.setTextureRect(rect); sprite.setPosition(pos);
    }

    void update(float dt, Vector2f playerPos, std::vector<Bullet>& bullets) {
        // Knockback decay
        knockbackX *= 0.85f;

        if (type == 2 || type == 4) { float ms = (type == 4) ? 3.2f : 6.f; speed = (playerPos.x < sprite.getPosition().x) ? -ms : ms; }
        if (isBoss) {
            // Boss moves faster in phase 2
            float ms = (hp <= maxHp / 2) ? 4.5f : 2.5f;
            speed = (playerPos.x < sprite.getPosition().x) ? -ms : ms;
        }
        sprite.move(speed + knockbackX, 0);
        if (type != 4 && !isBoss && (sprite.getPosition().x<left || sprite.getPosition().x>right)) speed = -speed;
        sprite.setScale(((speed + knockbackX) > 0 ? 1.f : -1.f) * (isBoss ? 2.f : 1.f), isBoss ? 2.f : 1.f);

        if (type == 3 || isBoss) {
            shootTimer += dt;
            float interval = isBoss ? (hp <= maxHp / 2 ? 0.6f : 1.0f) : 1.2f;
            if (shootTimer > interval) {
                Vector2f dir = playerPos - sprite.getPosition();
                float len = sqrt(dir.x * dir.x + dir.y * dir.y);
                if (isBoss) {
                    // Boss shoots 3-way spread
                    for (int s = -1;s <= 1;s++) {
                        Vector2f d2 = dir / len;
                        float angle = s * 0.3f;
                        Vector2f spread(d2.x * cos(angle) - d2.y * sin(angle), d2.x * sin(angle) + d2.y * cos(angle));
                        bullets.push_back(Bullet(sprite.getPosition(), spread * 10.f, true));
                    }
                }
                else {
                    bullets.push_back(Bullet(sprite.getPosition(), (dir / len) * 11.f, true));
                }
                shootTimer = 0;
            }
        }
        if (type != 4) { animFrame += 8.f * dt; if (animFrame >= 6) animFrame = 1; rect.left = (int)animFrame * 80; sprite.setTextureRect(rect); }
        if (hurtFlash > 0) { hurtFlash -= dt; sprite.setColor(Color(255, (Uint8)(50 + hurtFlash * 200 / 0.3f), (Uint8)(50 + hurtFlash * 200 / 0.3f))); }
        else { sprite.setColor(isBoss ? Color(220, 180, 255) : Color::White); }
    }

    void hit(float knockDir) {
        hp--; hurtFlash = 0.3f;
        knockbackX = knockDir * 8.f;
    }

    void drawHpBar(RenderWindow& app) const {
        if (maxHp <= 1) return;
        float bw = isBoss ? 200.f : 60.f, bh = isBoss ? 12.f : 6.f;
        Vector2f bpos = sprite.getPosition() + Vector2f(-bw / 2, isBoss ? -80.f : -45.f);
        RectangleShape bg(Vector2f(bw, bh)); bg.setPosition(bpos); bg.setFillColor(Color(60, 0, 0, 200)); app.draw(bg);
        float ratio = (float)hp / maxHp;
        RectangleShape bar(Vector2f(bw * ratio, bh)); bar.setPosition(bpos);
        bar.setFillColor(Color((Uint8)(255 * (1 - ratio)), (Uint8)(255 * ratio), 0, 230)); app.draw(bar);
    }
};

// ---- DEBESIS, BGPROP, WORLDTEXT, MOVINGPLATFORM, SPIKE (unchanged) ----
struct Cloud {
    CircleShape circles[4]; Vector2f vel;
    Cloud(Vector2f pos, Vector2f v, float scale) {
        float r = 50.f * scale;
        for (int i = 0;i < 4;i++) { circles[i].setRadius(r); circles[i].setFillColor(Color(255, 255, 255, 80)); }
        circles[0].setPosition(pos); circles[1].setPosition(pos.x + r * .8f, pos.y + r * .2f);
        circles[2].setPosition(pos.x + r * .4f, pos.y - r * .3f); circles[3].setPosition(pos.x + r * 1.2f, pos.y);
        vel = v;
    }
    void update(float dt) { for (int i = 0;i < 4;i++) circles[i].move(vel * dt); }
    void draw(RenderWindow& app) { for (int i = 0;i < 4;i++) app.draw(circles[i]); }
};
struct BgProp { RectangleShape shape; float startX, parallax; BgProp(float x, float y, float w, float h, Color c, float p) { shape.setPosition(x, y);shape.setSize(Vector2f(w, h));shape.setFillColor(c);startX = x;parallax = p; } };
struct WorldText { Text text; WorldText(std::string s, float x, float y, Font& f, Color c, int sz) { text.setFont(f);text.setString(s);text.setPosition(x, y);text.setFillColor(c);text.setCharacterSize(sz); } };
struct MovingPlatform {
    RectangleShape shape; float minX, maxX, minY, maxY, speedX, speedY;
    MovingPlatform(float x, float y, float w, float h, Color c, float mnX, float mxX, float mnY, float mxY, float sX, float sY) {
        shape.setSize(Vector2f(w, h));shape.setPosition(x, y);shape.setFillColor(c);
        shape.setOutlineThickness(2);shape.setOutlineColor(Color(0, 0, 0, 120));
        minX = mnX;maxX = mxX;minY = mnY;maxY = mxY;speedX = sX;speedY = sY;
    }
    void update(float dt) { shape.move(speedX * dt * 60.f, speedY * dt * 60.f); Vector2f p = shape.getPosition(); if (speedX != 0 && (p.x<minX || p.x>maxX))speedX = -speedX; if (speedY != 0 && (p.y<minY || p.y>maxY))speedY = -speedY; }
};
struct Spike { RectangleShape shape; Spike(float x, float y, float w) { shape.setSize(Vector2f(w, 20));shape.setPosition(x, y);shape.setFillColor(Color(200, 50, 50));shape.setOutlineThickness(1);shape.setOutlineColor(Color(255, 80, 80)); } };

// ---- SCORE POPUP ----
struct ScorePopup {
    Text text; float lifetime;
    ScorePopup(std::string s, Vector2f pos, Font& font, Color c = { 255,220,50 }) {
        text.setFont(font); text.setString(s); text.setCharacterSize(32);
        text.setPosition(pos); text.setFillColor(c);
        lifetime = 1.2f;
    }
    bool update(float dt) { lifetime -= dt; float a = std::max(0.f, lifetime / 1.2f); Color c = text.getFillColor(); c.a = (Uint8)(a * 255); text.setFillColor(c); text.move(0, -60.f * dt); return lifetime > 0; }
};

// ================================================================
//  VEKTORIAI
// ================================================================
std::vector<BgProp>            parallaxBgs;
std::vector<CircleShape>       stars;
std::vector<RectangleShape>    platforms;
std::vector<Sprite>            decorations;
std::vector<RectangleShape>    windowDecors;
std::vector<WorldText>         worldTexts;
std::vector<MovingPlatform>    movingPlatforms;
std::vector<Spike>             spikes;
std::vector<CrumblingPlatform> crumblingPlatforms;
std::vector<Car>               cars;
std::vector<ThrowingNeighbor>  neighbors;
std::vector<ThrowProjectile>   projectiles;
std::vector<ScorePopup>        scorePopups;

// ================================================================
//  DANGUS
// ================================================================
void drawSkyGradient(RenderWindow& app, int level, View& uiView) {
    app.setView(uiView);
    int strips = 20;
    for (int i = 0;i < strips;i++) {
        float t = (float)i / strips;
        Color top, bot;
        if (level == 1) { top = Color(255, (Uint8)(200 - t * 60), (Uint8)(80 - t * 60)); bot = Color(255, (Uint8)(170 - t * 50), (Uint8)(50 - t * 40)); }
        else if (level == 2) { top = Color((Uint8)(100 + t * 80), (Uint8)(160 + t * 70), 235); bot = Color((Uint8)(120 + t * 80), (Uint8)(180 + t * 50), 235); }
        else if (level == 3) { top = Color((Uint8)(5 + t * 10), (Uint8)(5 + t * 15), (Uint8)(30 + t * 20)); bot = Color((Uint8)(3 + t * 8), (Uint8)(3 + t * 10), (Uint8)(20 + t * 15)); }
        else { top = Color((Uint8)(80 + t * 40), (Uint8)(10), (Uint8)(10 + t * 5)); bot = Color((Uint8)(60 + t * 30), 10, 10); } // Level 4: hell
        VertexArray strip(Quads, 4);
        float y0 = (float)(i * H / strips), y1 = (float)((i + 1) * H / strips);
        strip[0] = Vertex(Vector2f(0, y0), top); strip[1] = Vertex(Vector2f((float)W, y0), top);
        strip[2] = Vertex(Vector2f((float)W, y1), bot); strip[3] = Vertex(Vector2f(0, y1), bot);
        app.draw(strip);
    }
}

// ================================================================
//  VIGNETE
// ================================================================
void drawVignette(RenderWindow& app, View& uiView, float intensity = 1.f) {
    app.setView(uiView);
    float h = H * .30f, ww = W * .25f;
    Uint8 edge = (Uint8)(150 * intensity);
    { VertexArray g(Quads, 4); g[0] = Vertex(Vector2f(0, 0), Color(0, 0, 0, edge)); g[1] = Vertex(Vector2f((float)W, 0), Color(0, 0, 0, edge)); g[2] = Vertex(Vector2f((float)W, h), Color(0, 0, 0, 0)); g[3] = Vertex(Vector2f(0, h), Color(0, 0, 0, 0)); app.draw(g); }
    { VertexArray g(Quads, 4); g[0] = Vertex(Vector2f(0, (float)H - h), Color(0, 0, 0, 0)); g[1] = Vertex(Vector2f((float)W, (float)H - h), Color(0, 0, 0, 0)); g[2] = Vertex(Vector2f((float)W, (float)H), Color(0, 0, 0, edge)); g[3] = Vertex(Vector2f(0, (float)H), Color(0, 0, 0, edge)); app.draw(g); }
    { VertexArray g(Quads, 4); g[0] = Vertex(Vector2f(0, 0), Color(0, 0, 0, (Uint8)(120 * intensity))); g[1] = Vertex(Vector2f(ww, 0), Color(0, 0, 0, 0)); g[2] = Vertex(Vector2f(ww, (float)H), Color(0, 0, 0, 0)); g[3] = Vertex(Vector2f(0, (float)H), Color(0, 0, 0, (Uint8)(120 * intensity))); app.draw(g); }
    { VertexArray g(Quads, 4); g[0] = Vertex(Vector2f((float)W - ww, 0), Color(0, 0, 0, 0)); g[1] = Vertex(Vector2f((float)W, 0), Color(0, 0, 0, (Uint8)(120 * intensity))); g[2] = Vertex(Vector2f((float)W, (float)H), Color(0, 0, 0, (Uint8)(120 * intensity))); g[3] = Vertex(Vector2f((float)W - ww, (float)H), Color(0, 0, 0, 0)); app.draw(g); }
}

// ================================================================
//  HUD
// ================================================================
void drawHearts(RenderWindow& app, Font& font, int lives_, float pulse) {
    float scale = 1.f + sin(pulse) * 0.05f;
    for (int i = 0;i < 3;i++) {
        Text heart; heart.setFont(font); heart.setString(i < lives_ ? "<3" : "o");
        heart.setCharacterSize((int)(50 * scale)); heart.setPosition(50.f + i * 65.f, 30.f);
        if (i < lives_) {
            float r = 220.f + sin(pulse + i * .5f) * 35.f; heart.setFillColor(Color((Uint8)r, 50, 80));
            Text shadow = heart; shadow.setFillColor(Color(0, 0, 0, 80)); shadow.setPosition(52.f + i * 65.f, 33.f); app.draw(shadow);
        }
        else heart.setFillColor(Color(80, 80, 80, 150));
        app.draw(heart);
    }
    Text hpLabel; hpLabel.setFont(font); hpLabel.setString("HP"); hpLabel.setCharacterSize(22);
    hpLabel.setPosition(50, 88); hpLabel.setFillColor(Color(200, 200, 200, 180)); app.draw(hpLabel);
}

void drawWeaponHUD(RenderWindow& app, Font& font, WeaponType wt, int shotAmmo, float anim) {
    float slideX = (1.f - std::min(1.f, anim * 4.f)) * (-200.f);
    RectangleShape bg(Vector2f(200, 70)); bg.setPosition(50 + slideX, H - 100.f);
    bg.setFillColor(Color(0, 0, 0, 160)); bg.setOutlineThickness(2);
    Color oc = wt == PISTOL ? Color(255, 220, 80) : wt == SHOTGUN ? Color(255, 140, 40) : Color(100, 200, 255);
    bg.setOutlineColor(oc); app.draw(bg);
    std::string wname = wt == PISTOL ? "[1] PISTOL" : wt == SHOTGUN ? "[2] SHOTGUN" : "[3] SNIPER";
    Text wt2; wt2.setFont(font); wt2.setString(wname); wt2.setCharacterSize(24);
    wt2.setPosition(60 + slideX, H - 92); wt2.setFillColor(oc); app.draw(wt2);
    if (wt == SHOTGUN) {
        Text ammo; ammo.setFont(font);
        ammo.setString("Ammo: " + std::to_string(shotAmmo));
        ammo.setCharacterSize(18); ammo.setPosition(60 + slideX, H - 62); ammo.setFillColor(Color(255, 180, 100)); app.draw(ammo);
    }
}

void drawScoreHUD(RenderWindow& app, Font& font, int score_) {
    Text sc; sc.setFont(font); sc.setString("SCORE: " + std::to_string(score_));
    sc.setCharacterSize(28); sc.setPosition(50, 110);
    sc.setFillColor(Color(255, 220, 80)); app.draw(sc);
}

void drawLevelBadge(RenderWindow& app, Font& font, int level, float glow) {
    float glowVal = (sin(glow) + 1.f) / 2.f;
    Color bgColor = (level == 1) ? Color(180, 100, 30) : (level == 2) ? Color(30, 100, 180) : (level == 3) ? Color(80, 30, 150) : Color(180, 30, 30);
    RectangleShape badge(Vector2f(180, 70)); badge.setPosition(W - 220.f, 20.f);
    badge.setFillColor(Color((Uint8)(bgColor.r * .3f), (Uint8)(bgColor.g * .3f), (Uint8)(bgColor.b * .3f), 200));
    badge.setOutlineThickness(2);
    badge.setOutlineColor(Color((Uint8)(bgColor.r * (.6f + glowVal * .4f)), (Uint8)(bgColor.g * (.6f + glowVal * .4f)), (Uint8)(bgColor.b * (.6f + glowVal * .4f)), 220));
    app.draw(badge);
    std::string lvlNames[] = { "","RAJONAS","MIESTAS","NAKTIS","PRAGARAS" };
    Text lvlText; lvlText.setFont(font); lvlText.setString("LVL " + std::to_string(level));
    lvlText.setCharacterSize(28); lvlText.setPosition(W - 210.f, 22.f);
    lvlText.setFillColor(Color((Uint8)(bgColor.r * (.8f + glowVal * .2f) + 50), (Uint8)(bgColor.g * (.8f + glowVal * .2f) + 50), (Uint8)(bgColor.b * (.8f + glowVal * .2f) + 50)));
    app.draw(lvlText);
    Text sub; sub.setFont(font); sub.setString(level <= 4 ? lvlNames[level] : "???");
    sub.setCharacterSize(18); sub.setPosition(W - 210.f, 58.f); sub.setFillColor(Color(200, 200, 200, 160)); app.draw(sub);
}

void drawTimerHUD(RenderWindow& app, Font& font, float t, float flash, bool hc) {
    std::string timeStr = floatToStr(t, 1) + "s";
    RectangleShape timeBg(Vector2f(220, 65)); timeBg.setPosition(W / 2.f - 110.f, 15.f);
    timeBg.setFillColor(Color(0, 0, 0, 160)); timeBg.setOutlineThickness(2);
    Color oc = hc ? Color(255, 50, 50, 200) : Color(255, 220, 50, 180);
    float fv = (sin(flash * 3.f) + 1.f) / 2.f;
    timeBg.setOutlineColor(Color(oc.r, oc.g, oc.b, (Uint8)(150 + fv * 100))); app.draw(timeBg);
    Text tt; tt.setFont(font); tt.setString(timeStr); tt.setCharacterSize(36);
    float tw = tt.getLocalBounds().width; tt.setPosition(W / 2.f - tw / 2.f, 22.f);
    tt.setFillColor(hc ? Color(255, 100, 100) : Color(255, 230, 80)); app.draw(tt);
    if (hc) { Text hcl; hcl.setFont(font); hcl.setString("! HARDCORE"); hcl.setCharacterSize(14); hcl.setPosition(W / 2.f - 45.f, 65.f); hcl.setFillColor(Color(255, 80, 80, 200)); app.draw(hcl); }
}

void drawQuestBanner(RenderWindow& app, Font& font, const std::string& msg, float timer) {
    if (timer <= 0) return;
    float alpha = std::min(1.f, timer) * std::min(1.f, (3.5f - timer) * 2.f);
    float slideY = (1.f - std::min(1.f, timer * 3.f)) * (-80.f);
    RectangleShape bg(Vector2f(700, 70)); bg.setPosition(W / 2.f - 350.f, 110.f + slideY);
    bg.setFillColor(Color(20, 20, 20, (Uint8)(180 * alpha))); bg.setOutlineThickness(2); bg.setOutlineColor(Color(100, 255, 100, (Uint8)(200 * alpha))); app.draw(bg);
    RectangleShape bar(Vector2f(6, 70)); bar.setPosition(W / 2.f - 350.f, 110.f + slideY); bar.setFillColor(Color(100, 255, 100, (Uint8)(230 * alpha))); app.draw(bar);
    Text t2; t2.setFont(font); t2.setString("[!] " + msg); t2.setCharacterSize(26);
    t2.setPosition(W / 2.f - 350.f + 20.f, 125.f + slideY); t2.setFillColor(Color(220, 255, 220, (Uint8)(230 * alpha))); app.draw(t2);
}

void drawMinimap(RenderWindow& app, Font& font, Vector2f playerPos, RectangleShape& finish_, bool canF) {
    float mapW = 300, mapH = 80, mapX = W - mapW - 20, mapY = 100, worldW = 12000, worldH = 1000;
    RectangleShape mapBg(Vector2f(mapW, mapH)); mapBg.setPosition(mapX, mapY);
    mapBg.setFillColor(Color(0, 0, 0, 160)); mapBg.setOutlineThickness(1.5f); mapBg.setOutlineColor(Color(100, 100, 100, 180)); app.draw(mapBg);
    float px2 = mapX + (playerPos.x / worldW) * mapW, py2 = mapY + (playerPos.y / worldH) * mapH;
    px2 = std::max(mapX, std::min(mapX + mapW - 6.f, px2)); py2 = std::max(mapY, std::min(mapY + mapH - 6.f, py2));
    CircleShape pd(5); pd.setOrigin(5, 5); pd.setPosition(px2, py2); pd.setFillColor(Color(100, 220, 100)); app.draw(pd);
    if (canF) {
        float fx = mapX + (finish_.getPosition().x / worldW) * mapW, fy = mapY + (finish_.getPosition().y / worldH) * mapH;
        fx = std::max(mapX, std::min(mapX + mapW - 6.f, fx)); fy = std::max(mapY, std::min(mapY + mapH - 6.f, fy));
        CircleShape fd(5); fd.setOrigin(5, 5); fd.setPosition(fx, fy); fd.setFillColor(Color(255, 220, 50)); app.draw(fd);
    }
    Text ml; ml.setFont(font); ml.setString("MAP"); ml.setCharacterSize(14); ml.setPosition(mapX + 5, mapY - 18); ml.setFillColor(Color(180, 180, 180, 180)); app.draw(ml);
}

void drawComboCounter(RenderWindow& app, Font& font, int killed, float animPulse) {
    if (killed == 0) return;
    float scale = 1.f + sin(animPulse * 5.f) * .04f;
    Text combo; combo.setFont(font); combo.setString(std::to_string(killed) + " PASALINTA");
    combo.setCharacterSize((int)(28 * scale)); combo.setPosition(50, 145); combo.setFillColor(Color(255, 180, 50));
    Text shadow = combo; shadow.setFillColor(Color(0, 0, 0, 100)); shadow.setPosition(52, 147);
    app.draw(shadow); app.draw(combo);
}

void drawDashIndicator(RenderWindow& app, Font& font, bool available, float cooldown) {
    float x = W / 2.f + 120.f, y = H - 80.f;
    RectangleShape bg(Vector2f(120, 50)); bg.setPosition(x, y);
    bg.setFillColor(Color(0, 0, 0, 140));
    bg.setOutlineThickness(2);
    bg.setOutlineColor(available ? Color(100, 220, 255, 200) : Color(80, 80, 80, 150));
    app.draw(bg);
    float barW = available ? 116.f : std::max(0.f, (1.f - cooldown / 0.8f) * 116.f);
    RectangleShape bar(Vector2f(barW, 10)); bar.setPosition(x + 2, y + 38);
    bar.setFillColor(available ? Color(100, 220, 255) : Color(60, 120, 180)); app.draw(bar);
    Text dt2; dt2.setFont(font); dt2.setString(available ? "DASH [SHIFT]" : "DASH...");
    dt2.setCharacterSize(18); dt2.setPosition(x + 5, y + 8);
    dt2.setFillColor(available ? Color(100, 220, 255) : Color(100, 100, 100)); app.draw(dt2);
}

void drawLevelClear(RenderWindow& app, Font& font, float timer, int lvl, float t) {
    float alpha = std::min(1.f, timer / 0.6f);
    RectangleShape ov(Vector2f(W, H)); ov.setFillColor(Color(0, 0, 0, (Uint8)(120 * alpha))); app.draw(ov);
    if (timer > 0.4f) {
        float ta = std::min(1.f, (timer - 0.4f) / 0.5f);
        float bounce = sin(timer * 8.f) * 5.f * (1.f - std::min(1.f, (timer - 0.4f) / 0.3f));
        Text cleared; cleared.setFont(font); cleared.setString("LYGIS " + std::to_string(lvl) + " IVYKDYTAS!");
        cleared.setCharacterSize(90); cleared.setPosition(W / 2.f - 420.f, H / 2.f - 80.f + bounce);
        cleared.setFillColor(Color(100, 255, 120, (Uint8)(230 * ta)));
        Text csh = cleared; csh.setFillColor(Color(0, 80, 0, (Uint8)(120 * ta))); csh.setPosition(W / 2.f - 415.f, H / 2.f - 74.f + bounce);
        app.draw(csh); app.draw(cleared);
        Text timeT; timeT.setFont(font); timeT.setString("Laikas: " + floatToStr(t, 1) + "s");
        timeT.setCharacterSize(42); timeT.setPosition(W / 2.f - 150.f, H / 2.f + 40.f);
        timeT.setFillColor(Color(255, 220, 80, (Uint8)(200 * ta))); app.draw(timeT);
    }
}

// ================================================================
//  SKYLINE / PLATFORM HELPERS
// ================================================================
void generateSkyline(float parallax, Color c, float yOffset) {
    float x = -2000;
    while (x < 12000) { float w = rand() % 300 + 200, h = rand() % 600 + 200; parallaxBgs.push_back(BgProp(x, 900 - h + yOffset, w, h, c, parallax)); x += w + (rand() % 100); }
}
void addPlatform(float x, float y, float w, float h, Color color) {
    RectangleShape rect(Vector2f(w, h)); rect.setPosition(x, y); rect.setFillColor(color);
    rect.setOutlineThickness(2); rect.setOutlineColor(Color(0, 0, 0, 120)); platforms.push_back(rect);
}

// ================================================================
//  LOAD LEVEL
// ================================================================
void loadLevel(int level, Sprite& player, Texture& t1, Texture& t2,
    Texture& e1, Texture& e2, Texture& soapTex, Texture& wallTex,
    std::vector<Enemy*>& enemies, RectangleShape& finish,
    RectangleShape& food, RectangleShape& diamond, Font& font) {

    enemiesDefeated = 0;
    for (auto e : enemies) delete e; enemies.clear();
    platforms.clear(); decorations.clear(); parallaxBgs.clear(); stars.clear();
    windowDecors.clear(); worldTexts.clear();
    movingPlatforms.clear(); spikes.clear();
    crumblingPlatforms.clear(); cars.clear(); neighbors.clear(); projectiles.clear();
    scorePopups.clear();
    boltQuest = NONE; showPhone = false; hasStolenItem = false;
    currentWeapon = PISTOL; shotgunAmmo = 6;
    isDashing = false; dashAvailable = true; dashTimer = 0; dashCooldown = 0;
    hasDoubleJump = true; coyoteTimer = 0; jumpBufferTimer = 0;
    playerTrail.clear();

    addPlatform(-1000, 900, 20000, 200, Color::Transparent);

    // ============================================================
    //  LYGIS 1 — RAJONAS
    // ============================================================
    if (level == 1) {
        generateSkyline(0.2f, Color(200, 140, 100, 200), 100);
        generateSkyline(0.5f, Color(160, 110, 80, 220), 250);
        player.setTexture(t1); player.setPosition(200, 850);

        worldTexts.push_back(WorldText("ZONA 1: GATVE", 220, 760, font, Color(255, 210, 80), 30));
        addPlatform(-500, 895, 4000, 15, Color(55, 55, 55));
        addPlatform(0, 868, 320, 28, Color(110, 105, 95));
        addPlatform(650, 868, 200, 28, Color(110, 105, 95));
        addPlatform(1200, 868, 180, 28, Color(110, 105, 95));
        addPlatform(1650, 868, 160, 28, Color(110, 105, 95));
        spikes.push_back(Spike(320, 877, 330));
        spikes.push_back(Spike(850, 877, 350));
        spikes.push_back(Spike(1380, 877, 270));
        worldTexts.push_back(WorldText("! AUTOMOBILIAI", 350, 798, font, Color(255, 80, 80), 24));
        cars.push_back(Car(500, 818, -4.0f, 50, 2600, Color(180, 50, 50)));
        cars.push_back(Car(900, 818, 3.5f, 50, 2600, Color(50, 90, 190)));
        cars.push_back(Car(1400, 818, -5.0f, 50, 2600, Color(50, 160, 70)));
        cars.push_back(Car(1900, 818, 4.5f, 50, 2600, Color(200, 150, 30)));
        cars.push_back(Car(2300, 818, -3.8f, 50, 2600, Color(160, 60, 160)));

        addPlatform(2000, 580, 450, 310, Color(88, 84, 80));
        addPlatform(2000, 560, 450, 22, Color(55, 52, 48));
        addPlatform(2020, 530, 6, 30, Color(40, 40, 40));
        addPlatform(1960, 700, 85, 15, Color(90, 88, 84));
        addPlatform(1940, 645, 85, 15, Color(90, 88, 84));
        addPlatform(1920, 590, 85, 15, Color(90, 88, 84));
        addPlatform(1900, 535, 85, 15, Color(90, 88, 84));
        for (int i = 0;i < 5;i++) for (int j = 0;j < 3;j++) {
            if (rand() % 10 > 2) {
                RectangleShape win(Vector2f(34, 48));
                float wx = 2030.f + i * 78.f, wy = 590.f + j * 85.f;
                win.setPosition(wx, wy);
                bool lit = rand() % 100 > 35;
                win.setFillColor(lit ? Color(255, 230, 120, 210) : Color(35, 35, 55, 210));
                windowDecors.push_back(win);
                if (lit && rand() % 100 > 55) neighbors.push_back(ThrowingNeighbor(wx + 17, wy - 28, 1.4f + (float)(rand() % 18) / 10.f));
            }
        }
        enemies.push_back(new Enemy(e1, Vector2f(2150, 518), 2000, 2450, 1, false));
        enemies.push_back(new Enemy(e1, Vector2f(2350, 518), 2000, 2450, 1, true));

        worldTexts.push_back(WorldText("ZONA 2: GRIU VANCIU TILTAS", 2850, 660, font, Color(255, 160, 50), 30));
        addPlatform(2800, 730, 200, 20, Color(90, 88, 84));
        spikes.push_back(Spike(3000, 880, 1200));
        crumblingPlatforms.push_back(CrumblingPlatform(3050, 690, 140));
        crumblingPlatforms.push_back(CrumblingPlatform(3260, 640, 130));
        crumblingPlatforms.push_back(CrumblingPlatform(3460, 690, 120, Color(140, 80, 50)));
        crumblingPlatforms.push_back(CrumblingPlatform(3650, 630, 130));
        crumblingPlatforms.push_back(CrumblingPlatform(3850, 670, 120, Color(140, 80, 50)));
        crumblingPlatforms.push_back(CrumblingPlatform(4050, 700, 140));
        worldTexts.push_back(WorldText("STOVEJIMAS = GRIUVIMAS!", 3100, 610, font, Color(255, 100, 50), 22));
        addPlatform(4250, 730, 220, 20, Color(90, 88, 84));

        addPlatform(4500, 380, 400, 520, Color(82, 80, 86));
        addPlatform(4500, 360, 400, 22, Color(50, 48, 54));
        addPlatform(4880, 500, 80, 15, Color(88, 85, 82));
        addPlatform(4900, 440, 80, 15, Color(88, 85, 82));
        addPlatform(4920, 390, 80, 15, Color(88, 85, 82));
        for (int i = 0;i < 4;i++) for (int j = 0;j < 4;j++) {
            RectangleShape win(Vector2f(34, 48));
            float wx = 4525.f + i * 85.f, wy = 385.f + j * 80.f;
            win.setPosition(wx, wy);
            bool lit = rand() % 100 > 30;
            win.setFillColor(lit ? Color(255, 235, 130, 210) : Color(30, 30, 50, 210));
            windowDecors.push_back(win);
            if (lit && rand() % 100 > 40) neighbors.push_back(ThrowingNeighbor(wx + 17, wy - 28, 1.1f + (float)(rand() % 22) / 10.f));
        }
        spikes.push_back(Spike(4250, 880, 500));
        enemies.push_back(new Enemy(e1, Vector2f(4630, 318), 4500, 4900, 1, false));
        enemies.push_back(new Enemy(e2, Vector2f(4800, 318), 4500, 4900, 3, false));
        addPlatform(5100, 750, 200, 20, Color(90, 88, 84));

        worldTexts.push_back(WorldText("ZONA 3: PAVOJAUS PRAJA", 5180, 660, font, Color(255, 90, 90), 30));
        spikes.push_back(Spike(5300, 880, 2200));
        movingPlatforms.push_back(MovingPlatform(5350, 680, 120, 20, Color(110, 150, 75), 5300, 5800, 680, 680, 0.055f, 0));
        movingPlatforms.push_back(MovingPlatform(5900, 580, 110, 20, Color(110, 150, 75), 5900, 5900, 430, 640, 0, 0.065f));
        movingPlatforms.push_back(MovingPlatform(6150, 510, 120, 20, Color(110, 150, 75), 6000, 6500, 510, 510, 0.075f, 0));
        movingPlatforms.push_back(MovingPlatform(6600, 590, 110, 20, Color(110, 150, 75), 6600, 6600, 390, 660, 0, 0.085f));
        movingPlatforms.push_back(MovingPlatform(6850, 540, 130, 20, Color(110, 150, 75), 6750, 7250, 540, 540, 0.070f, 0));
        enemies.push_back(new Enemy(e2, Vector2f(5700, 340), 5500, 6000, 3, false));
        enemies.push_back(new Enemy(e2, Vector2f(6400, 300), 6200, 6700, 3, false));
        addPlatform(7500, 720, 250, 20, Color(90, 88, 84));

        worldTexts.push_back(WorldText("ZONA 4: STOGU PARKURAS", 7560, 640, font, Color(100, 255, 150), 30));
        addPlatform(7700, 560, 370, 320, Color(88, 84, 78));
        addPlatform(7700, 540, 370, 22, Color(56, 52, 46));
        addPlatform(7680, 670, 75, 15, Color(85, 82, 78));
        addPlatform(7660, 615, 75, 15, Color(85, 82, 78));
        addPlatform(7640, 560, 75, 15, Color(85, 82, 78));
        addPlatform(8170, 420, 380, 460, Color(82, 79, 85));
        addPlatform(8170, 400, 380, 22, Color(50, 47, 53));
        crumblingPlatforms.push_back(CrumblingPlatform(8070, 510, 105, Color(140, 90, 55)));
        addPlatform(8650, 260, 420, 620, Color(78, 75, 82));
        addPlatform(8650, 240, 420, 22, Color(46, 43, 50));
        crumblingPlatforms.push_back(CrumblingPlatform(8550, 360, 105, Color(140, 90, 55)));
        spikes.push_back(Spike(7600, 880, 1800));
        enemies.push_back(new Enemy(e1, Vector2f(7870, 498), 7700, 8100, 1, true));
        enemies.push_back(new Enemy(e1, Vector2f(8300, 358), 8170, 8600, 1, true));
        enemies.push_back(new Enemy(e2, Vector2f(8750, 198), 8650, 9070, 3, true));
        finish.setPosition(8920, 80);
        worldTexts.push_back(WorldText("ISEJIMAS", 8900, 10, font, Color::Green, 46));
        worldTexts.push_back(WorldText("Nugalek 3 priesus!", 8850, 52, font, Color(180, 255, 180), 22));
        // Shotgun pickup
        worldTexts.push_back(WorldText("[SHOTGUN]", 3400, 580, font, Color(255, 140, 40), 22));
    }

    // ============================================================
    //  LYGIS 2 — MIESTAS
    // ============================================================
    else if (level == 2) {
        generateSkyline(0.2f, Color(120, 160, 200, 180), 0);
        generateSkyline(0.5f, Color(80, 120, 170, 200), 150);
        player.setTexture(t2); player.setPosition(200, 850);

        addPlatform(500, 800, 200, 20, Color(100, 100, 100));
        addPlatform(800, 700, 150, 20, Color(100, 100, 100));
        addPlatform(1050, 580, 150, 20, Color(100, 100, 100));
        spikes.push_back(Spike(600, 880, 600));

        addPlatform(1300, 400, 500, 500, Color(100, 100, 120));
        worldTexts.push_back(WorldText("JAMMI", 1450, 310, font, Color::Red, 70));
        food.setPosition(1550, 350);
        enemies.push_back(new Enemy(e1, Vector2f(1400, 360), 1300, 1800, 1, false));

        addPlatform(1900, 600, 150, 20, Color(100, 100, 100));
        addPlatform(2150, 480, 150, 20, Color(100, 100, 100));
        spikes.push_back(Spike(1800, 880, 500));
        addPlatform(2400, 500, 400, 400, Color(100, 100, 120));
        enemies.push_back(new Enemy(e1, Vector2f(2500, 460), 2400, 2800, 1, false));

        addPlatform(2900, 700, 200, 20, Color(100, 100, 100));
        addPlatform(3100, 920, 2000, 20, Color(50, 70, 50));
        addPlatform(3100, 840, 20, 80, Color(50, 70, 50));
        addPlatform(5080, 840, 20, 80, Color(50, 70, 50));
        addPlatform(3100, 820, 2000, 20, Color(50, 70, 50));
        worldTexts.push_back(WorldText("KANALIZACIJA", 3150, 840, font, Color(80, 200, 80), 22));
        addPlatform(3200, 750, 160, 20, Color(100, 100, 100));
        addPlatform(3500, 650, 160, 20, Color(100, 100, 100));
        movingPlatforms.push_back(MovingPlatform(3800, 700, 150, 20, Color(120, 160, 90), 3700, 4200, 700, 700, 0.05f, 0));
        addPlatform(4300, 600, 160, 20, Color(100, 100, 100));
        addPlatform(4600, 700, 160, 20, Color(100, 100, 100));
        spikes.push_back(Spike(3100, 880, 2000));
        enemies.push_back(new Enemy(e1, Vector2f(3600, 610), 3400, 4400, 1, true));
        enemies.push_back(new Enemy(e1, Vector2f(4400, 560), 4200, 5000, 1, true));

        addPlatform(5100, 550, 350, 350, Color(100, 100, 120));
        addPlatform(5550, 580, 150, 20, Color(100, 100, 100));
        addPlatform(5800, 450, 400, 450, Color(100, 100, 120));
        addPlatform(6300, 500, 150, 20, Color(100, 100, 100));
        movingPlatforms.push_back(MovingPlatform(6550, 550, 140, 20, Color(120, 160, 90), 6550, 6550, 400, 650, 0, 0.05f));
        addPlatform(6800, 350, 450, 550, Color(100, 100, 120));
        addPlatform(7350, 400, 150, 20, Color(100, 100, 100));
        movingPlatforms.push_back(MovingPlatform(7600, 450, 150, 20, Color(120, 160, 90), 7500, 8000, 450, 450, 0.06f, 0));
        spikes.push_back(Spike(5000, 880, 3000));
        enemies.push_back(new Enemy(e1, Vector2f(5200, 510), 5100, 5500, 1, false));
        enemies.push_back(new Enemy(e1, Vector2f(5900, 410), 5800, 6300, 1, true));
        enemies.push_back(new Enemy(e2, Vector2f(6900, 310), 6800, 7300, 3, true));

        addPlatform(8100, 300, 600, 600, Color(100, 100, 120));
        worldTexts.push_back(WorldText("KLIENTAS", 8250, 210, font, Color::Green, 55));
        finish.setPosition(8350, 50);
        addPlatform(8000, 500, 150, 20, Color(100, 100, 100));
        movingPlatforms.push_back(MovingPlatform(8800, 400, 150, 20, Color(120, 160, 90), 8700, 9200, 400, 400, 0.07f, 0));
        spikes.push_back(Spike(8000, 880, 1500));
        enemies.push_back(new Enemy(e2, Vector2f(8200, 260), 8100, 8700, 3, true));
        enemies.push_back(new Enemy(e1, Vector2f(8700, 360), 8500, 9000, 1, true));
        enemies.push_back(new Enemy(soapTex, Vector2f(-800, 860), 0, 0, 4, false));
        boltQuest = NOT_ACCEPTED; showPhone = true;
        showQuestBanner("Naujas Bolt uzsakymas!");
    }

    // ============================================================
    //  LYGIS 3 — NAKTIS
    // ============================================================
    else if (level == 3) {
        generateSkyline(0.1f, Color(15, 15, 45, 220), -100);
        generateSkyline(0.4f, Color(25, 25, 65, 200), 100);
        generateSkyline(0.7f, Color(35, 35, 85, 180), 200);
        for (int i = 0;i < 250;i++) {
            float r = (float)(rand() % 3 + 1); CircleShape s(r); s.setOrigin(r, r);
            s.setFillColor(Color(255, 255, 255, (Uint8)(rand() % 150 + 80)));
            s.setPosition((float)(rand() % (W * 5)), (float)(rand() % (H / 2 + 200))); stars.push_back(s);
        }
        player.setTexture(e1); player.setPosition(200, 850);

        addPlatform(600, 750, 150, 20, Color(50, 50, 70));
        addPlatform(850, 630, 130, 20, Color(50, 50, 70));
        addPlatform(1100, 510, 130, 20, Color(50, 50, 70));
        addPlatform(1300, 500, 350, 400, Color(78, 75, 82));
        addPlatform(1750, 530, 130, 20, Color(50, 50, 70));
        addPlatform(2000, 650, 130, 20, Color(50, 50, 70));
        spikes.push_back(Spike(500, 880, 800));
        spikes.push_back(Spike(1500, 880, 600));
        enemies.push_back(new Enemy(e2, Vector2f(1000, 470), 850, 1600, 3, false));
        enemies.push_back(new Enemy(e2, Vector2f(1900, 610), 1700, 2400, 3, false));

        addPlatform(2300, 750, 200, 20, Color(50, 50, 70));
        worldTexts.push_back(WorldText("! PAVOJINGA ZONA", 2300, 670, font, Color(255, 80, 80), 28));
        movingPlatforms.push_back(MovingPlatform(2700, 700, 130, 20, Color(80, 60, 120), 2600, 3100, 700, 700, 0.05f, 0));
        movingPlatforms.push_back(MovingPlatform(3300, 600, 120, 20, Color(80, 60, 120), 3300, 3300, 450, 700, 0, 0.06f));
        movingPlatforms.push_back(MovingPlatform(3700, 550, 120, 20, Color(80, 60, 120), 3500, 4100, 550, 550, 0.07f, 0));
        movingPlatforms.push_back(MovingPlatform(4300, 500, 110, 20, Color(80, 60, 120), 4300, 4300, 350, 600, 0, 0.08f));
        movingPlatforms.push_back(MovingPlatform(4700, 600, 130, 20, Color(80, 60, 120), 4600, 5100, 600, 600, 0.06f, 0));
        movingPlatforms.push_back(MovingPlatform(5300, 500, 120, 20, Color(80, 60, 120), 5300, 5300, 400, 650, 0, 0.07f));
        enemies.push_back(new Enemy(e2, Vector2f(3500, 510), 3300, 4200, 3, true));
        enemies.push_back(new Enemy(e2, Vector2f(4600, 510), 4300, 5200, 3, true));

        addPlatform(5700, 700, 200, 20, Color(50, 50, 70));
        addPlatform(5900, 400, 300, 500, Color(78, 75, 82));
        addPlatform(6300, 430, 150, 20, Color(50, 50, 70));
        addPlatform(6550, 300, 350, 600, Color(78, 75, 82));
        addPlatform(7000, 350, 150, 20, Color(50, 50, 70));
        addPlatform(7200, 200, 400, 700, Color(78, 75, 82));
        addPlatform(7700, 250, 130, 20, Color(50, 50, 70));
        movingPlatforms.push_back(MovingPlatform(7950, 350, 130, 20, Color(80, 60, 120), 7900, 8400, 350, 350, 0.06f, 0));
        addPlatform(8500, 400, 200, 20, Color(50, 50, 70));
        spikes.push_back(Spike(5900, 880, 3000));
        enemies.push_back(new Enemy(e2, Vector2f(6100, 360), 5900, 6600, 3, false));
        enemies.push_back(new Enemy(e2, Vector2f(6700, 260), 6550, 7100, 3, true));
        enemies.push_back(new Enemy(e2, Vector2f(7400, 160), 7200, 7800, 3, true));
        enemies.push_back(new Enemy(e2, Vector2f(8200, 360), 8000, 8700, 3, true));

        addPlatform(8900, 500, 200, 20, Color(50, 50, 70));
        addPlatform(9200, 100, 400, 800, Color(78, 75, 82));
        diamond.setPosition(9350, 50);
        worldTexts.push_back(WorldText("DEIMANTAS", 9270, -30, font, Color::Cyan, 36));
        addPlatform(9700, 400, 150, 20, Color(50, 50, 70));
        movingPlatforms.push_back(MovingPlatform(10000, 500, 130, 20, Color(80, 60, 120), 9900, 10500, 500, 500, 0.08f, 0));
        movingPlatforms.push_back(MovingPlatform(10700, 450, 120, 20, Color(80, 60, 120), 10700, 10700, 300, 550, 0, 0.07f));
        addPlatform(11000, 600, 200, 20, Color(50, 50, 70));
        movingPlatforms.push_back(MovingPlatform(11300, 550, 130, 20, Color(80, 60, 120), 11200, 11700, 550, 550, 0.09f, 0));
        addPlatform(11800, 650, 300, 20, Color(50, 50, 70));
        spikes.push_back(Spike(9700, 880, 3000));
        enemies.push_back(new Enemy(e2, Vector2f(9400, 60), 9200, 9700, 3, true));
        enemies.push_back(new Enemy(e2, Vector2f(10200, 460), 10000, 10800, 3, true));
        enemies.push_back(new Enemy(e2, Vector2f(11100, 560), 10900, 11500, 3, true));
        finish.setPosition(12200, 610);
        worldTexts.push_back(WorldText("ISEJIMAS", 12180, 540, font, Color::Green, 40));
    }

    // ============================================================
    //  LYGIS 4 — PRAGARAS (BOSS LEVEL) — NAUJAS
    // ============================================================
    else if (level == 4) {
        generateSkyline(0.2f, Color(120, 20, 20, 200), 100);
        generateSkyline(0.5f, Color(80, 10, 10, 220), 250);
        for (int i = 0;i < 200;i++) {
            float r = (float)(rand() % 2 + 1); CircleShape s(r); s.setOrigin(r, r);
            s.setFillColor(Color(255, (Uint8)(rand() % 80), 0, (Uint8)(rand() % 120 + 80)));
            s.setPosition((float)(rand() % (W * 5)), (float)(rand() % (H))); stars.push_back(s);
        }
        player.setTexture(t1); player.setPosition(200, 850);
        worldTexts.push_back(WorldText("! PRAGARAS !", 300, 720, font, Color(255, 80, 20), 50));
        worldTexts.push_back(WorldText("Nugalek BOSA!", 300, 780, font, Color(255, 150, 80), 28));

        addPlatform(-500, 895, 3000, 15, Color(100, 20, 20));
        addPlatform(500, 780, 150, 20, Color(120, 30, 30));
        addPlatform(750, 680, 130, 20, Color(120, 30, 30));
        addPlatform(1000, 560, 130, 20, Color(120, 30, 30));
        spikes.push_back(Spike(700, 880, 800));
        movingPlatforms.push_back(MovingPlatform(1250, 580, 120, 20, Color(150, 40, 40), 1200, 1800, 580, 580, 0.06f, 0));
        movingPlatforms.push_back(MovingPlatform(1950, 500, 110, 20, Color(150, 40, 40), 1950, 1950, 350, 600, 0, 0.07f));
        addPlatform(2200, 450, 200, 20, Color(120, 30, 30));
        spikes.push_back(Spike(1500, 880, 1000));
        enemies.push_back(new Enemy(e2, Vector2f(1500, 440), 1300, 2000, 3, true));
        enemies.push_back(new Enemy(e2, Vector2f(2100, 410), 2000, 2500, 3, true));

        addPlatform(2600, 300, 800, 600, Color(100, 20, 20));
        addPlatform(2600, 280, 800, 22, Color(70, 10, 10));
        spikes.push_back(Spike(2500, 880, 1000));
        enemies.push_back(new Enemy(e2, Vector2f(2800, 260), 2600, 3400, 3, true));
        enemies.push_back(new Enemy(e2, Vector2f(3100, 260), 2600, 3400, 3, true));

        // MINI-BOSS (3 HP)
        worldTexts.push_back(WorldText("MINI BOSAS!", 3500, 260, font, Color(255, 50, 50), 38));
        enemies.push_back(new Enemy(e2, Vector2f(3600, 260), 3400, 3900, 3, false, 3, false));

        movingPlatforms.push_back(MovingPlatform(3900, 600, 130, 20, Color(180, 50, 50), 3800, 4500, 600, 600, 0.08f, 0));
        movingPlatforms.push_back(MovingPlatform(4600, 500, 120, 20, Color(180, 50, 50), 4600, 4600, 300, 600, 0, 0.09f));
        movingPlatforms.push_back(MovingPlatform(4900, 400, 130, 20, Color(180, 50, 50), 4800, 5500, 400, 400, 0.10f, 0));
        spikes.push_back(Spike(3900, 880, 2000));

        addPlatform(5600, 250, 1000, 650, Color(80, 15, 15));
        addPlatform(5600, 230, 1000, 22, Color(50, 5, 5));
        worldTexts.push_back(WorldText("GALUTINIS BOSAS", 5700, 120, font, Color(255, 30, 30), 55));
        worldTexts.push_back(WorldText("PIKTASIS KAIMYNAS", 5700, 185, font, Color(255, 80, 50), 30));
        // Boss — 8 HP
        enemies.push_back(new Enemy(e2, Vector2f(6100, 170), 5600, 6600, 3, false, 8, true));
        for (int i = 0;i < 3;i++) enemies.push_back(new Enemy(e1, Vector2f(5700.f + i * 250, 210), 5600, 6600, 1, true));
        spikes.push_back(Spike(5500, 880, 2000));

        addPlatform(7700, 400, 200, 20, Color(120, 30, 30));
        movingPlatforms.push_back(MovingPlatform(8000, 450, 150, 20, Color(180, 50, 50), 7900, 8600, 450, 450, 0.07f, 0));
        addPlatform(8700, 300, 300, 20, Color(120, 30, 30));
        spikes.push_back(Spike(7600, 880, 1500));

        finish.setPosition(9100, 230);
        worldTexts.push_back(WorldText("PERGALE!", 9050, 150, font, Color::Yellow, 60));
        worldTexts.push_back(WorldText("Nugalek bosa!", 9050, 222, font, Color(255, 200, 100), 26));
    }
}

// ================================================================
//  DEATH SCREEN
// ================================================================
void drawDeathScreen(RenderWindow& app, Font& font, float timer) {
    float alpha = std::min(1.f, timer / 0.8f);
    RectangleShape overlay(Vector2f(W, H)); overlay.setFillColor(Color(150, 0, 0, (Uint8)(180 * alpha))); app.draw(overlay);
    if (timer > 0.5f) {
        float ta = std::min(1.f, (timer - 0.5f) / 0.5f);
        Text died; died.setFont(font); died.setString("MIRETE"); died.setCharacterSize(120);
        died.setPosition(W / 2.f - 250.f, H / 2.f - 120.f); died.setFillColor(Color(255, 80, 80, (Uint8)(230 * ta)));
        Text ds = died; ds.setFillColor(Color(0, 0, 0, (Uint8)(150 * ta))); ds.setPosition(W / 2.f - 244.f, H / 2.f - 113.f);
        app.draw(ds); app.draw(died);
        Text sub; sub.setFont(font); sub.setString(hardcoreMode ? "Pradedame is naujo..." : "Grizk i lygi...");
        sub.setCharacterSize(40); sub.setPosition(W / 2.f - 200.f, H / 2.f + 30.f); sub.setFillColor(Color(255, 200, 200, (Uint8)(200 * ta))); app.draw(sub);
    }
}

// ================================================================
//  MAIN
// ================================================================
int main() {
    srand((unsigned)time(NULL));
    loadScores();

    RenderWindow app(VideoMode(W, H), "Rajonu isgyvenimai - PATOBULINTA", Style::Default);
    app.setFramerateLimit(60);

    Texture tHero, tBolt, tEnemy1, tEnemy2, tSoap, tAsphalt, tWall;
    tHero.loadFromFile("resources/hero.png");
    tBolt.loadFromFile("resources/hero2.png");
    tEnemy1.loadFromFile("resources/enemy1.png");
    tEnemy2.loadFromFile("resources/enemy2.png");
    tSoap.loadFromFile("resources/soap.png");
    tAsphalt.loadFromFile("resources/asphalt.png"); tAsphalt.setRepeated(true);
    tWall.loadFromFile("resources/wall.png"); tWall.setRepeated(true);

    SoundBuffer sadBuf; sadBuf.loadFromFile("resources/sad.mp3");
    Sound sadSound(sadBuf);

    Font font; font.loadFromFile("resources/arialbd.ttf");

    // Menu
    RectangleShape startBtn(Vector2f(500, 110)); startBtn.setFillColor(Color(30, 140, 60)); startBtn.setPosition(W / 2 - 250, H / 2 - 60); startBtn.setOutlineThickness(3); startBtn.setOutlineColor(Color(80, 220, 100));
    RectangleShape hardBtn(Vector2f(500, 100)); hardBtn.setFillColor(Color(140, 30, 30)); hardBtn.setPosition(W / 2 - 250, H / 2 + 80); hardBtn.setOutlineThickness(3); hardBtn.setOutlineColor(Color(220, 80, 80));

    // Phone UI
    RectangleShape phoneBg(Vector2f(320, 550)); phoneBg.setFillColor(Color(20, 20, 20)); phoneBg.setOutlineThickness(8); phoneBg.setOutlineColor(Color(50, 50, 50));
    RectangleShape batBody(Vector2f(40, 20)); batBody.setFillColor(Color::Transparent); batBody.setOutlineThickness(2); batBody.setOutlineColor(Color::White);
    RectangleShape batLevel(Vector2f(5, 16)); batLevel.setFillColor(Color::Red);
    Text batTxt("3%", font, 14); batTxt.setFillColor(Color::Red);
    Text phoneTxt("BOLT FOOD\n12:00\nJAMMI\n3 Kebabai\n3.4km", font, 28);
    RectangleShape acceptBtn(Vector2f(240, 70)); acceptBtn.setFillColor(Color(0, 180, 0));
    Text bestText; bestText.setFont(font); bestText.setCharacterSize(30); bestText.setFillColor(Color::Cyan);

    CircleShape sun(100.f); sun.setOrigin(100, 100);
    CircleShape sunGlow(140.f); sunGlow.setOrigin(140, 140);

    Sprite sprPlayer; IntRect pRect(0, 0, 80, 80); sprPlayer.setTextureRect(pRect); sprPlayer.setOrigin(40.f, 40.f);
    RectangleShape ground(Vector2f(15000, 200)); ground.setPosition(-1000, 900); ground.setTexture(&tAsphalt); ground.setTextureRect(IntRect(0, 0, 15000, 200));
    RectangleShape finish(Vector2f(150, 250)); finish.setFillColor(Color::Green); finish.setOutlineThickness(3); finish.setOutlineColor(Color(100, 255, 100));
    RectangleShape kebab(Vector2f(60, 60)); kebab.setFillColor(Color::Yellow); kebab.setOutlineThickness(2); kebab.setOutlineColor(Color(255, 180, 0));
    RectangleShape diamond(Vector2f(50, 50)); diamond.setFillColor(Color::Cyan); diamond.setOutlineThickness(2); diamond.setOutlineColor(Color(100, 220, 255));

    std::vector<Enemy*> enemies;
    std::vector<Particle> particles;
    std::vector<Cloud*> clouds;
    std::vector<Bullet> bullets;

    for (int i = 0;i < 20;i++)
        clouds.push_back(new Cloud(Vector2f((float)(rand() % 10000), (float)(rand() % 400 + 50)), Vector2f((float)(rand() % 20 + 5) * 0.1f, 0), (float)(rand() % 15 + 5) / 10.f));

    View gameView(FloatRect(0, 0, W, H));
    View uiView(FloatRect(0, 0, W, H));

    loadLevel(1, sprPlayer, tHero, tBolt, tEnemy1, tEnemy2, tSoap, tWall, enemies, finish, kebab, diamond, font);

    float dy = 0;
    Clock gameClock;
    float menuPulse = 0, finishGlow = 0;
    bool onGround = false;

    while (app.isOpen()) {
        float dt = gameClock.restart().asSeconds();
        if (dt > 0.05f) dt = 0.05f;

        // Hit-stop: freeze briefly on kills
        if (hitStopTimer > 0) {
            hitStopTimer -= dt;
            if (hitStopTimer > 0) { app.display(); continue; }
            hitStopTimer = 0;
        }

        Vector2f mouseWorld = app.mapPixelToCoords(Mouse::getPosition(app), uiView);

        hudHeartPulse += dt * 2.f; hudLevelGlow += dt * 1.5f; timerFlash += dt; menuPulse += dt; finishGlow += dt * 3.f; sunPulse += dt * 0.8f;
        if (questBannerTimer > 0) questBannerTimer -= dt;
        if (dashCooldown > 0) dashCooldown -= dt;
        if (weaponSwitchAnim > 0) weaponSwitchAnim -= dt;

        Event event;
        while (app.pollEvent(event)) {
            if (event.type == Event::Closed) app.close();
            if (event.type == Event::MouseButtonPressed) {
                if (gameState == MENU) {
                    if (startBtn.getGlobalBounds().contains(mouseWorld)) {
                        gameState = PLAYING; gameTimer.restart(); totalTime = 0; score = 0;
                        loadLevel(currentLevel, sprPlayer, tHero, tBolt, tEnemy1, tEnemy2, tSoap, tWall, enemies, finish, kebab, diamond, font);
                    }
                    if (hardBtn.getGlobalBounds().contains(mouseWorld)) hardcoreMode = !hardcoreMode;
                }
                else if (gameState == PLAYING) {
                    if (showPhone && mouseWorld.x > W - 310 && mouseWorld.y > H - 140) {
                        boltQuest = GO_PICKUP; showPhone = false; showQuestBanner("Eik pasiimti uzsakymo!");
                    }
                    else if (currentLevel >= 2) {
                        // Shoot based on weapon
                        Vector2f dir(sprPlayer.getScale().x > 0 ? 1.f : -1.f, 0);
                        if (currentWeapon == PISTOL) {
                            bullets.push_back(Bullet(sprPlayer.getPosition(), dir * 15.f, false, PISTOL));
                        }
                        else if (currentWeapon == SHOTGUN && shotgunAmmo > 0) {
                            shotgunAmmo--;
                            for (int s = -2;s <= 2;s++) {
                                Vector2f spread(dir.x, s * 0.18f);
                                bullets.push_back(Bullet(sprPlayer.getPosition(), spread * 14.f, false, SHOTGUN));
                            }
                            triggerScreenShake(5.f, 0.15f);
                        }
                        else if (currentWeapon == SNIPER) {
                            bullets.push_back(Bullet(sprPlayer.getPosition(), dir * 28.f, false, SNIPER));
                        }
                    }
                }
            }
            if (event.type == Event::KeyPressed) {
                if (event.key.code == Keyboard::Escape) {
                    if (gameState == PLAYING) gameState = PAUSED;
                    else if (gameState == PAUSED) gameState = PLAYING;
                    else app.close();
                }
                // Jump with buffer
                if (event.key.code == Keyboard::Space && gameState == PLAYING) {
                    jumpBufferTimer = JUMP_BUFFER;
                }
                // Weapon switch
                if (gameState == PLAYING) {
                    if (event.key.code == Keyboard::Num1) { currentWeapon = PISTOL; weaponSwitchAnim = 0.5f; }
                    if (event.key.code == Keyboard::Num2) { currentWeapon = SHOTGUN; weaponSwitchAnim = 0.5f; }
                    if (event.key.code == Keyboard::Num3) { currentWeapon = SNIPER; weaponSwitchAnim = 0.5f; }
                }
                // Cheat: level skip
                if (event.key.code == Keyboard::Right && gameState == PLAYING) {
                    currentLevel = std::min(4, currentLevel + 1);
                    loadLevel(currentLevel, sprPlayer, tHero, tBolt, tEnemy1, tEnemy2, tSoap, tWall, enemies, finish, kebab, diamond, font);
                    dy = 0;
                }
                if (event.key.code == Keyboard::Left && gameState == PLAYING) {
                    currentLevel = std::max(1, currentLevel - 1);
                    loadLevel(currentLevel, sprPlayer, tHero, tBolt, tEnemy1, tEnemy2, tSoap, tWall, enemies, finish, kebab, diamond, font);
                    dy = 0;
                }
            }
        }

        // ============================================================
        //  PAUZĖ
        // ============================================================
        if (gameState == PAUSED) {
            app.setView(uiView);
            RectangleShape ov(Vector2f(W, H)); ov.setFillColor(Color(0, 0, 0, 160)); app.draw(ov);
            Text pt; pt.setFont(font); pt.setString("PAUZĖ"); pt.setCharacterSize(100);
            pt.setPosition(W / 2.f - 200.f, H / 2.f - 100.f); pt.setFillColor(Color(255, 220, 80)); app.draw(pt);
            Text hint; hint.setFont(font); hint.setString("ESC - testi"); hint.setCharacterSize(36);
            hint.setPosition(W / 2.f - 120.f, H / 2.f + 40.f); hint.setFillColor(Color(200, 200, 200)); app.draw(hint);
            app.display(); continue;
        }

        // ============================================================
        //  MENIU
        // ============================================================
        if (gameState == MENU) {
            app.setView(uiView);
            for (int i = 0;i < 20;i++) {
                float t = (float)i / 20.f;
                VertexArray strip(Quads, 4);
                float y0 = t * H, y1 = (t + 1.f / 20.f) * H;
                Color c1(15, 15, (Uint8)(40 + t * 20)), c2(10, 10, (Uint8)(35 + (t + 0.05f) * 20));
                strip[0] = Vertex(Vector2f(0, y0), c1); strip[1] = Vertex(Vector2f((float)W, y0), c1);
                strip[2] = Vertex(Vector2f((float)W, y1), c2); strip[3] = Vertex(Vector2f(0, y1), c2);
                app.draw(strip);
            }
            for (int i = 0;i < 100;i++) {
                float blink = sin(menuPulse * 2.f + i * 0.3f) * .5f + .5f;
                CircleShape star(1.5f); star.setPosition((float)((i * 197 + 50) % W), (float)((i * 137 + 30) % (H / 2)));
                star.setFillColor(Color(255, 255, 255, (Uint8)(blink * 200))); app.draw(star);
            }
            Text title1; title1.setFont(font); title1.setString("Rajono"); title1.setCharacterSize(110); title1.setPosition(W / 2.f - 290.f, H / 2.f - 340.f); title1.setFillColor(Color(255, 200, 50));
            Text title2; title2.setFont(font); title2.setString("ISGYVENIMAI"); title2.setCharacterSize(90); title2.setPosition(W / 2.f - 350.f, H / 2.f - 240.f);
            float glowP = (sin(menuPulse * 2.f) + 1.f) / 2.f;
            title2.setFillColor(Color((Uint8)(200 + glowP * 55), (Uint8)(80 + glowP * 40), 50));
            Text ts1 = title1; ts1.setFillColor(Color(0, 0, 0, 100)); ts1.setPosition(W / 2.f - 285.f, H / 2.f - 335.f); app.draw(ts1);
            Text ts2 = title2; ts2.setFillColor(Color(0, 0, 0, 100)); ts2.setPosition(W / 2.f - 345.f, H / 2.f - 235.f); app.draw(ts2);
            app.draw(title1); app.draw(title2);

            RectangleShape scoreBg(Vector2f(400, 110)); scoreBg.setPosition(W / 2.f - 200.f, H / 2.f - 180.f);
            scoreBg.setFillColor(Color(0, 0, 0, 140)); scoreBg.setOutlineThickness(1); scoreBg.setOutlineColor(Color(80, 80, 80, 180)); app.draw(scoreBg);
            bestText.setString("Normal: " + (bestNormal < 9999 ? floatToStr(bestNormal, 1) + "s" : "---") + "  HC: " + (bestHardcore < 9999 ? floatToStr(bestHardcore, 1) + "s" : "---"));
            bestText.setPosition(W / 2.f - 180.f, H / 2.f - 170.f); app.draw(bestText);

            float btnScale = 1.f + sin(menuPulse * 3.f) * .02f;
            startBtn.setScale(btnScale, btnScale); startBtn.setPosition(W / 2.f - 250.f * btnScale, H / 2.f - 55.f); app.draw(startBtn);
            hardBtn.setFillColor(hardcoreMode ? Color(180, 40, 40) : Color(100, 30, 30)); app.draw(hardBtn);
            Text bt1(">  STRART", font, 42); bt1.setPosition(W / 2.f - 200.f, H / 2.f - 45.f); bt1.setFillColor(Color::White); app.draw(bt1);
            Text bt2("HARDCORE: " + std::string(hardcoreMode ? "! IJUNGTA" : "ISJUNGTA"), font, 32);
            bt2.setPosition(W / 2.f - 180.f, H / 2.f + 100.f); bt2.setFillColor(Color(255, 180, 180)); app.draw(bt2);
            Text hint; hint.setFont(font);
            hint.setString("A/D-judeti  SPACE-solioti  SHIFT-dash  1/2/3-ginklai  KLIK-saudyti  ESC-pauze");
            hint.setCharacterSize(20); hint.setPosition(W / 2.f - 420.f, H - 60.f); hint.setFillColor(Color(150, 150, 150, 200)); app.draw(hint);
            Text lvlHint; lvlHint.setFont(font); lvlHint.setString("4 LYGIAI:  RAJONAS -> MIESTAS -> NAKTIS -> PRAGARAS (BOSAS)");
            lvlHint.setCharacterSize(22); lvlHint.setPosition(W / 2.f - 360.f, H - 90.f); lvlHint.setFillColor(Color(255, 180, 100, 220)); app.draw(lvlHint);

            drawVignette(app, uiView, 1.5f);
            app.display(); continue;
        }

        // ============================================================
        //  LYGIO AIŠKIMAS
        // ============================================================
        if (gameState == LEVEL_CLEAR) {
            levelClearTimer += dt;
            drawSkyGradient(app, currentLevel, uiView);
            app.setView(uiView);
            drawLevelClear(app, font, levelClearTimer, currentLevel, totalTime);
            if (levelClearTimer > 2.5f) {
                if (currentLevel < 4) {
                    currentLevel++;
                    loadLevel(currentLevel, sprPlayer, tHero, tBolt, tEnemy1, tEnemy2, tSoap, tWall, enemies, finish, kebab, diamond, font);
                    dy = 0; gameState = PLAYING; gameTimer.restart();
                }
                else {
                    saveScore(totalTime); gameState = MENU; currentLevel = 1; lives = 3; score = 0;
                    loadLevel(1, sprPlayer, tHero, tBolt, tEnemy1, tEnemy2, tSoap, tWall, enemies, finish, kebab, diamond, font);
                }
            }
            app.display(); continue;
        }

        // ============================================================
        //  ŽAIDIMO LOGIKA
        // ============================================================
        if (gameState == PLAYING) {
            totalTime = gameTimer.getElapsedTime().asSeconds();
            bool moving = false;

            // Dash
            if (isDashing) {
                dashTimer -= dt;
                sprPlayer.move(dashDir * DASH_SPEED, 0);
                if (dashTimer <= 0) { isDashing = false; dashCooldown = 0.8f; }
            }
            else {
                if (Keyboard::isKeyPressed(Keyboard::A)) { sprPlayer.move(-playerSpeed, 0); sprPlayer.setScale(-1.f, 1.f); moving = true; }
                if (Keyboard::isKeyPressed(Keyboard::D)) { sprPlayer.move(playerSpeed, 0); sprPlayer.setScale(1.f, 1.f); moving = true; }
            }

            // Dash activation
            if (Keyboard::isKeyPressed(Keyboard::LShift) && dashAvailable && !isDashing && dashCooldown <= 0) {
                isDashing = true; dashAvailable = false; dashTimer = DASH_DURATION;
                dashDir = sprPlayer.getScale().x > 0 ? 1.f : -1.f;
                // Dash particles
                for (int i = 0;i < 8;i++) particles.push_back(Particle(sprPlayer.getPosition(), Color(100, 200, 255, 200), 1.5f, 0.01f));
                triggerScreenShake(3.f, 0.1f);
            }

            dy += GRAVITY; sprPlayer.move(0, dy);
            onGround = false;
            wasOnGround = onGround;

            if (sprPlayer.getPosition().y >= 860) { sprPlayer.setPosition(sprPlayer.getPosition().x, 860); dy = 0; onGround = true; }

            for (auto& plat : platforms) {
                if (sprPlayer.getGlobalBounds().intersects(plat.getGlobalBounds()) && dy >= 0 && sprPlayer.getPosition().y < plat.getPosition().y + 20) {
                    sprPlayer.setPosition(sprPlayer.getPosition().x, plat.getPosition().y - 40); dy = 0; onGround = true;
                }
            }
            for (auto& mp : movingPlatforms) {
                mp.update(dt);
                if (sprPlayer.getGlobalBounds().intersects(mp.shape.getGlobalBounds()) && dy >= 0 && sprPlayer.getPosition().y < mp.shape.getPosition().y + 20) {
                    sprPlayer.setPosition(sprPlayer.getPosition().x, mp.shape.getPosition().y - 40);
                    sprPlayer.move(mp.speedX * dt * 60.f, 0); dy = 0; onGround = true;
                }
            }
            for (auto& cp : crumblingPlatforms) {
                bool isOn = cp.playerOn(sprPlayer, dy);
                cp.update(dt, isOn);
                if (isOn && !cp.gone && !cp.falling) { sprPlayer.setPosition(sprPlayer.getPosition().x, cp.shape.getPosition().y - 40); dy = 0; onGround = true; }
            }

            // Coyote time
            if (onGround) { coyoteTimer = COYOTE_TIME; hasDoubleJump = true; dashAvailable = true; }
            else coyoteTimer -= dt;

            // Jump buffer
            if (jumpBufferTimer > 0) {
                jumpBufferTimer -= dt;
                if (coyoteTimer > 0 && dy >= 0) {
                    dy = JUMP_FORCE; coyoteTimer = 0; jumpBufferTimer = 0;
                    for (int i = 0;i < 5;i++) particles.push_back(Particle(sprPlayer.getPosition() + Vector2f(0, 30), Color(200, 200, 200, 120), 0.4f));
                }
                else if (!onGround && hasDoubleJump && dy > -2.f) {
                    // Double jump
                    dy = DOUBLE_JUMP_F; hasDoubleJump = false; jumpBufferTimer = 0;
                    for (int i = 0;i < 12;i++) particles.push_back(Particle(sprPlayer.getPosition() + Vector2f(0, 20), Color(100, 200, 255, 200), 1.2f, 0.02f));
                    triggerScreenShake(2.f, 0.08f);
                }
            }

            // Shotgun pickup in level 1
            if (currentLevel == 1) {
                FloatRect shotgunZone(3350, 560, 120, 60);
                if (sprPlayer.getGlobalBounds().intersects(shotgunZone) && currentWeapon != SHOTGUN) {
                    currentWeapon = SHOTGUN; shotgunAmmo = 6; weaponSwitchAnim = 0.5f;
                    showQuestBanner("SHOTGUN RASTAS! [2] - shotgun, [1] - pistol");
                }
            }

            bool playerHit = false;

            for (auto& sp : spikes) if (sprPlayer.getGlobalBounds().intersects(sp.shape.getGlobalBounds())) { playerHit = true; break; }
            if (!playerHit) for (auto& car : cars) { car.update(dt); if (sprPlayer.getGlobalBounds().intersects(car.getBounds())) { playerHit = true; break; } }

            for (auto& nb : neighbors) {
                if (nb.update(dt, sprPlayer.getPosition().x))
                    projectiles.push_back(ThrowProjectile(Vector2f(nb.x, nb.y), nb.getThrowVel(sprPlayer.getPosition().x, sprPlayer.getPosition().y)));
            }
            for (auto& pr : projectiles) {
                pr.update(dt);
                if (pr.active && sprPlayer.getGlobalBounds().intersects(pr.getBounds())) { playerHit = true; pr.active = false; }
            }
            projectiles.erase(std::remove_if(projectiles.begin(), projectiles.end(), [](const ThrowProjectile& p) {return !p.active;}), projectiles.end());

            if (onGround && moving) {
                pAnim += 12.f * dt; if (pAnim >= 5) pAnim = 1; pRect.left = (int)pAnim * 80;
                if (rand() % 5 == 0) particles.push_back(Particle(sprPlayer.getPosition() + Vector2f(0, 30), Color(180, 180, 180, 80), 0.25f));
            }
            else if (!onGround) pRect.left = 5 * 80;
            else pRect.left = 0;
            if (isDashing) pRect.left = 3 * 80;
            sprPlayer.setTextureRect(pRect);

            // Player trail
            playerTrail.push_front({ sprPlayer.getPosition(),isDashing ? 1.f : 0.f });
            if (playerTrail.size() > 12) playerTrail.pop_back();

            // Enemies
            for (auto e : enemies) e->update(dt, sprPlayer.getPosition(), bullets);
            for (auto& b : bullets) b.update(dt);

            std::vector<int> bulletsToRemove, enemiesToRemove;
            for (int bi = 0;bi < (int)bullets.size();bi++) {
                if (bullets[bi].dead()) { bulletsToRemove.push_back(bi); continue; }
                if (bullets[bi].fromEnemy) {
                    if (sprPlayer.getGlobalBounds().contains(bullets[bi].shape.getPosition())) { playerHit = true; bulletsToRemove.push_back(bi); }
                }
                else {
                    bool bulletHit = false;
                    for (int ei = 0;ei < (int)enemies.size();ei++) {
                        if (enemies[ei]->type != 4 && enemies[ei]->sprite.getGlobalBounds().contains(bullets[bi].shape.getPosition())) {
                            float knockDir = bullets[bi].vel.x > 0 ? 1.f : -1.f;
                            enemies[ei]->hit(knockDir);
                            if (enemies[ei]->hp <= 0) {
                                Vector2f epos = enemies[ei]->sprite.getPosition();
                                int pts = enemies[ei]->isBoss ? 500 : (enemies[ei]->maxHp > 1 ? 150 : 100);
                                score += pts;
                                scorePopups.push_back(ScorePopup("+" + std::to_string(pts), epos, font));
                                for (int p = 0;p < 20;p++) particles.push_back(Particle(epos, Color(255, 100, 30), 2.f, 0.08f));
                                for (int p = 0;p < 10;p++) particles.push_back(Particle(epos, Color(255, 200, 50), 1.5f, 0.04f));
                                triggerScreenShake(enemies[ei]->isBoss ? 18.f : 8.f, enemies[ei]->isBoss ? 0.5f : 0.3f);
                                triggerHitStop(enemies[ei]->isBoss ? 0.12f : 0.06f);
                                enemiesToRemove.push_back(ei); enemiesDefeated++;
                                showQuestBanner(enemies[ei]->isBoss ? "BOSAS NUGALETAS! +500" : "Priesas pasalintas!");
                            }
                            else {
                                // Flash only, enemy survives
                                triggerScreenShake(4.f, 0.1f);
                                scorePopups.push_back(ScorePopup("HIT!", enemies[ei]->sprite.getPosition(), font, Color(255, 80, 80)));
                            }
                            bulletsToRemove.push_back(bi); bulletHit = true; break;
                        }
                    }
                    if (!bulletHit && abs(bullets[bi].shape.getPosition().x - sprPlayer.getPosition().x) > 2000) bulletsToRemove.push_back(bi);
                }
            }

            for (int ei = 0;ei < (int)enemies.size();ei++)
                if (sprPlayer.getGlobalBounds().intersects(enemies[ei]->sprite.getGlobalBounds())) { playerHit = true; break; }

            // Deduplicate removes
            std::sort(bulletsToRemove.begin(), bulletsToRemove.end()); bulletsToRemove.erase(std::unique(bulletsToRemove.begin(), bulletsToRemove.end()), bulletsToRemove.end());
            for (int i = (int)bulletsToRemove.size() - 1;i >= 0;i--) bullets.erase(bullets.begin() + bulletsToRemove[i]);
            std::sort(enemiesToRemove.begin(), enemiesToRemove.end()); enemiesToRemove.erase(std::unique(enemiesToRemove.begin(), enemiesToRemove.end()), enemiesToRemove.end());
            for (int i = (int)enemiesToRemove.size() - 1;i >= 0;i--) { delete enemies[enemiesToRemove[i]]; enemies.erase(enemies.begin() + enemiesToRemove[i]); }

            // Score popups
            scorePopups.erase(std::remove_if(scorePopups.begin(), scorePopups.end(), [&](ScorePopup& sp) { return !sp.update(dt); }), scorePopups.end());

            bool reloadedLevel = false;
            if (playerHit && !isDashing) { // Dash gives invincibility
                lives--;
                Vector2f ppos = sprPlayer.getPosition();
                for (int p = 0;p < 18;p++) particles.push_back(Particle(ppos, Color(255, 60, 60), 1.8f, 0.07f));
                triggerScreenShake(14.f, 0.5f); sadSound.play();
                if (hardcoreMode) currentLevel = 1;
                if (lives <= 0) { currentLevel = 1; lives = 3; gameState = MENU; score = 0; }
                bullets.clear(); particles.clear();
                loadLevel(currentLevel, sprPlayer, tHero, tBolt, tEnemy1, tEnemy2, tSoap, tWall, enemies, finish, kebab, diamond, font);
                showQuestBanner(lives <= 0 ? "Zaidimas baigtas!" : "Oi! Gavote zala!"); dy = 0;
                reloadedLevel = true;
            }

            if (currentLevel == 2 && sprPlayer.getGlobalBounds().intersects(kebab.getGlobalBounds()) && boltQuest == GO_PICKUP) {
                boltQuest = GO_DELIVER; showQuestBanner("Kebabas paimtas! Pristatyk klientui!"); score += 200;
                scorePopups.push_back(ScorePopup("+200", sprPlayer.getPosition(), font, Color(255, 180, 50)));
            }
            if (currentLevel == 3 && sprPlayer.getGlobalBounds().intersects(diamond.getGlobalBounds()) && !hasStolenItem) {
                hasStolenItem = true; showQuestBanner("Deimantas pavogtas! Bek!"); score += 300;
                scorePopups.push_back(ScorePopup("+300", sprPlayer.getPosition(), font, Color(100, 220, 255)));
            }

            // Level 4: must kill the boss (hp>1 enemy) to finish
            bool bossKilledL4 = true;
            if (currentLevel == 4) {
                for (auto e : enemies) if (e->isBoss) { bossKilledL4 = false; break; }
            }

            canFinish = (currentLevel == 1 && enemiesDefeated >= 3) ||
                (currentLevel == 2 && boltQuest == GO_DELIVER) ||
                (currentLevel == 3 && hasStolenItem) ||
                (currentLevel == 4 && bossKilledL4);

            if (!reloadedLevel && sprPlayer.getGlobalBounds().intersects(finish.getGlobalBounds()) && canFinish) {
                bullets.clear(); particles.clear();
                score += 1000; // Level clear bonus
                scorePopups.push_back(ScorePopup("+1000 LYGIS!", sprPlayer.getPosition(), font, Color(100, 255, 100)));
                gameState = LEVEL_CLEAR; levelClearTimer = 0;
                reloadedLevel = true;
            }

            if (!reloadedLevel) {
                for (auto& p : particles) p.update(dt);
                particles.erase(std::remove_if(particles.begin(), particles.end(), [](const Particle& p) {return p.isDead();}), particles.end());
            }
        }

        // ============================================================
        //  PIEŠIMAS
        // ============================================================
        drawSkyGradient(app, currentLevel, uiView);
        app.setView(gameView);

        Vector2f shakeOffset(0, 0);
        if (screenShakeTimer > 0) {
            screenShakeTimer -= dt; if (screenShakeTimer < 0) screenShakeTimer = 0;
            float s = screenShakeMagnitude * (screenShakeTimer / std::max(screenShakeMagnitude, 0.01f));
            if (s > 0.5f) shakeOffset = Vector2f(((float)(rand() % 1000) / 1000.f * 2 - 1) * s, ((float)(rand() % 1000) / 1000.f * 2 - 1) * s);
        }
        float targetX = std::max(sprPlayer.getPosition().x, (float)W / 2) + shakeOffset.x;
        gameView.setCenter(targetX, H / 2.f + shakeOffset.y);
        app.setView(gameView);

        // Sun
        float glowR = 140.f + sin(sunPulse) * 10.f; sunGlow.setRadius(glowR); sunGlow.setOrigin(glowR, glowR);
        Color sunColor = (currentLevel == 1) ? Color(255, 200, 100) : (currentLevel == 2) ? Color(255, 255, 180) : (currentLevel == 3) ? Color(180, 180, 220) : Color(255, 80, 20);
        sunGlow.setFillColor(Color(sunColor.r, sunColor.g, sunColor.b, 40));
        sun.setRadius(100.f + sin(sunPulse) * 5.f); sun.setOrigin(100.f + sin(sunPulse) * 5.f, 100.f + sin(sunPulse) * 5.f);
        sun.setFillColor(Color(sunColor.r, sunColor.g, sunColor.b, 210));
        sun.setPosition(gameView.getCenter().x - 600, 150); sunGlow.setPosition(sun.getPosition());
        app.draw(sunGlow); app.draw(sun);

        if (currentLevel == 3 || currentLevel == 4) { app.setView(uiView); for (auto& s : stars) app.draw(s); app.setView(gameView); }

        for (auto& bg : parallaxBgs) {
            bg.shape.setPosition(bg.startX + gameView.getCenter().x * (1.f - bg.parallax) - W / 2, bg.shape.getPosition().y);
            app.draw(bg.shape);
        }
        for (auto c : clouds) { c->update(dt); c->draw(app); }
        for (auto& d : decorations) app.draw(d);
        for (auto& win : windowDecors) {
            if (currentLevel == 3 || currentLevel == 4) {
                float blink = sin(sunPulse * 3.f + win.getPosition().x * .01f) * .1f + .9f;
                Color wc = win.getFillColor(); wc.a = (Uint8)(wc.a * blink); win.setFillColor(wc);
            }
            app.draw(win);
        }
        for (auto& text : worldTexts) app.draw(text.text);
        for (auto& plat : platforms) app.draw(plat);

        for (auto& mp : movingPlatforms) {
            float glow = (sin(sunPulse * 3.f + mp.shape.getPosition().x * .01f) + 1.f) / 2.f;
            RectangleShape gs = mp.shape;
            Color gc = mp.shape.getFillColor();
            gs.setFillColor(Color(gc.r, gc.g, gc.b, (Uint8)(40 + glow * 40)));
            gs.setSize(Vector2f(mp.shape.getSize().x + 8, mp.shape.getSize().y + 8));
            gs.setPosition(mp.shape.getPosition().x - 4, mp.shape.getPosition().y - 4);
            app.draw(gs); app.draw(mp.shape);
        }
        for (auto& cp : crumblingPlatforms) cp.draw(app);

        for (auto& sp : spikes) {
            float sw = sp.shape.getSize().x, sx = sp.shape.getPosition().x, sy = sp.shape.getPosition().y;
            int count = (int)(sw / 20);
            for (int i = 0;i < count;i++) {
                ConvexShape tri(3);
                tri.setPoint(0, Vector2f(sx + i * 20, sy + 18));
                tri.setPoint(1, Vector2f(sx + i * 20 + 10, sy));
                tri.setPoint(2, Vector2f(sx + i * 20 + 20, sy + 18));
                tri.setFillColor(Color(200, 50, 50)); tri.setOutlineThickness(1); tri.setOutlineColor(Color(255, 80, 80));
                app.draw(tri);
            }
        }

        for (auto& car : cars) car.draw(app);
        for (auto& nb : neighbors) nb.draw(app, font);
        for (auto& pr : projectiles) if (pr.active) app.draw(pr.shape);
        app.draw(ground);

        // Shotgun pickup indicator (level 1)
        if (currentLevel == 1 && currentWeapon != SHOTGUN) {
            RectangleShape spickup(Vector2f(100, 50)); spickup.setPosition(3350, 560);
            spickup.setFillColor(Color(255, 140, 40, 160)); spickup.setOutlineThickness(2);
            spickup.setOutlineColor(Color(255, 200, 80, (Uint8)(150 + sin(sunPulse * 4) * 100)));
            app.draw(spickup);
        }

        if (canFinish) {
            float fg = (sin(finishGlow) + 1.f) / 2.f;
            finish.setOutlineColor(Color(50, (Uint8)(150 + fg * 105), 50, (Uint8)(150 + fg * 105)));
            app.draw(finish);
        }
        if (currentLevel == 2 && boltQuest == GO_PICKUP) { float kp = (sin(sunPulse * 4.f) + 1.f) / 2.f; kebab.setOutlineColor(Color(255, (Uint8)(150 + kp * 100), 0, 200)); app.draw(kebab); }
        if (currentLevel == 3 && !hasStolenItem) { float dp = (sin(sunPulse * 5.f) + 1.f) / 2.f; diamond.setOutlineColor(Color(50, (Uint8)(200 + dp * 55), 255, 200)); app.draw(diamond); }

        // Player trail (dash)
        for (int i = 0;i < (int)playerTrail.size();i++) {
            auto& tp = playerTrail[i];
            if (tp.alpha > 0.3f) {
                float a = (1.f - (float)i / playerTrail.size()) * tp.alpha * 180.f;
                float r = 15.f * (1.f - (float)i / playerTrail.size());
                CircleShape tc(r); tc.setOrigin(r, r); tc.setPosition(tp.pos);
                tc.setFillColor(Color(100, 200, 255, (Uint8)a)); app.draw(tc);
            }
        }

        for (auto& p : particles) app.draw(p.shape);
        for (auto& b : bullets) {
            // Sniper trail
            if (b.weapon == SNIPER && !b.fromEnemy) {
                RectangleShape trail(Vector2f(30, 3)); trail.setOrigin(30, 1.5f);
                trail.setPosition(b.shape.getPosition() - b.vel * 1.5f);
                float angle = atan2(b.vel.y, b.vel.x) * 180.f / 3.14159f;
                trail.setRotation(angle); trail.setFillColor(Color(100, 200, 255, 100)); app.draw(trail);
            }
            app.draw(b.shape);
        }
        for (auto e : enemies) { app.draw(e->sprite); e->drawHpBar(app); }

        // Score popups (world space)
        for (auto& sp : scorePopups) app.draw(sp.text);

        app.draw(sprPlayer);

        // ---- UI ----
        app.setView(uiView);
        drawVignette(app, uiView, 1.f);
        drawHearts(app, font, lives, hudHeartPulse);
        drawScoreHUD(app, font, score);
        drawLevelBadge(app, font, currentLevel, hudLevelGlow);
        drawTimerHUD(app, font, totalTime, timerFlash, hardcoreMode);
        drawMinimap(app, font, sprPlayer.getPosition(), finish, canFinish);
        drawComboCounter(app, font, enemiesDefeated, timerFlash);
        drawQuestBanner(app, font, questBannerText, questBannerTimer);
        drawWeaponHUD(app, font, currentWeapon, shotgunAmmo, weaponSwitchAnim);
        drawDashIndicator(app, font, dashAvailable, dashCooldown);

        if (showPhone) {
            phoneBg.setPosition(W - 350, H - 580); phoneTxt.setPosition(W - 320, H - 500);
            acceptBtn.setPosition(W - 310, H - 140); batBody.setPosition(W - 100, H - 560);
            batLevel.setPosition(W - 98, H - 558); batTxt.setPosition(W - 140, H - 560);
            app.draw(phoneBg); app.draw(phoneTxt); app.draw(acceptBtn);
            app.draw(batBody); app.draw(batLevel); app.draw(batTxt);
            Text bTxt("PRIIMTI", font, 30); bTxt.setPosition(W - 245, H - 122); app.draw(bTxt);
        }

        // Level 4 boss HP bar (big)
        if (currentLevel == 4) {
            for (auto e : enemies) {
                if (e->isBoss) {
                    float bw = 600, bh = 30;
                    RectangleShape bbg(Vector2f(bw, bh)); bbg.setPosition(W / 2.f - bw / 2, H - 60);
                    bbg.setFillColor(Color(40, 0, 0, 200)); bbg.setOutlineThickness(2); bbg.setOutlineColor(Color(200, 50, 50)); app.draw(bbg);
                    float ratio = (float)e->hp / e->maxHp;
                    RectangleShape bbar(Vector2f(bw * ratio, bh)); bbar.setPosition(W / 2.f - bw / 2, H - 60);
                    float pulse2 = (sin(sunPulse * 6.f) + 1.f) / 2.f;
                    bbar.setFillColor(Color((Uint8)(200 + pulse2 * 55), (Uint8)(50 * ratio), 50, 230)); app.draw(bbar);
                    Text bname; bname.setFont(font); bname.setString("PIKTASIS KAIMYNAS");
                    bname.setCharacterSize(22); bname.setPosition(W / 2.f - 140.f, H - 55.f); bname.setFillColor(Color(255, 150, 150)); app.draw(bname);
                    break;
                }
            }
        }

        app.display();
    }

    for (auto e : enemies) delete e;
    for (auto c : clouds) delete c;
    return 0;
}
