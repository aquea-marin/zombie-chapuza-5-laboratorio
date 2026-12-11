// ============================================================================
//  ZOMBIE CHAPUZA — shooter de supervivencia (deliberadamente cutre)
//  Aqua Campanis · proyecto fan no oficial
//
//  C++20 + raylib. Sin assets externos: todo son cuadrados, círculos y mala
//  suerte. Compilado con CMake o Makefile.
// ============================================================================

#include "raylib.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <random>
#include <string>
#include <vector>

namespace {

// ---------------------------------------------------------------------------
// Constantes de juego
// ---------------------------------------------------------------------------

constexpr int ARENA_W = 1900;
constexpr int ARENA_H = 1400;
constexpr float PLAYER_RADIUS = 17.0f;
constexpr float PLAYER_SPEED = 250.0f;
constexpr float DASH_SPEED = 720.0f;
constexpr float DASH_TIME = 0.14f;
constexpr float DASH_COOLDOWN = 1.4f;
constexpr int MAG_SIZE = 12;
constexpr float RELOAD_TIME = 1.25f;
constexpr float FIRE_INTERVAL = 0.115f;
constexpr float BULLET_SPEED = 720.0f;
constexpr float WAVE_INTERVAL = 26.0f;
constexpr float HIT_COOLDOWN = 0.75f;
constexpr int MAX_PARTICLES = 500;
constexpr float GRENADE_COOLDOWN = 2.2f;

const Color C_BG = {22, 24, 28, 255};
const Color C_FLOOR_A = {34, 40, 42, 255};
const Color C_FLOOR_B = {39, 44, 46, 255};
const Color C_PUDDLE = {28, 56, 62, 160};
const Color C_WHITE = {245, 245, 240, 255};
const Color C_GREY = {150, 155, 160, 255};
const Color C_DARKGREY = {70, 75, 80, 255};
const Color C_RED = {214, 72, 72, 255};
const Color C_GREEN = {118, 196, 96, 255};
const Color C_YELLOW = {240, 200, 70, 255};
const Color C_CYAN = {86, 200, 210, 255};
const Color C_ORANGE = {235, 140, 60, 255};
const Color C_PURPLE = {160, 110, 200, 255};

// ---------------------------------------------------------------------------
// Utilidades
// ---------------------------------------------------------------------------

float clampf(float v, float lo, float hi) { return std::max(lo, std::min(hi, v)); }

float length(Vector2 v) { return std::sqrt(v.x * v.x + v.y * v.y); }

Vector2 scaled(Vector2 v, float s) { return {v.x * s, v.y * s}; }

Vector2 normalized(Vector2 v) {
    float l = length(v);
    if (l < 0.0001f) return {0.0f, 0.0f};
    return {v.x / l, v.y / l};
}

Vector2 direction(Vector2 from, Vector2 to) { return normalized({to.x - from.x, to.y - from.y}); }

float distanceBetween(Vector2 a, Vector2 b) {
    return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y));
}

Color withAlpha(Color c, float a) {
    c.a = static_cast<unsigned char>(clampf(a, 0.0f, 1.0f) * 255.0f);
    return c;
}

std::mt19937 rng(static_cast<unsigned int>(time(nullptr)));

float randomFloat(float lo, float hi) {
    std::uniform_real_distribution<float> dist(lo, hi);
    return dist(rng);
}

int randomInt(int lo, int hi) {
    std::uniform_int_distribution<int> dist(lo, hi);
    return dist(rng);
}

// ---------------------------------------------------------------------------
// Tipos
// ---------------------------------------------------------------------------

enum class GameState { Playing, Paused, GameOver };

struct Bullet {
    Vector2 pos{};
    Vector2 vel{};
    float life = 0.0f;
    int damage = 1;
};

struct Zombie {
    Vector2 pos{};
    Vector2 face{1.0f, 0.0f};
    float hp = 3.0f;
    float maxHp = 3.0f;
    float speed = 70.0f;
    float radius = 15.0f;
    float flash = 0.0f;
    float wander = 0.0f;
    int kind = 0;  // 0 normal, 1 corredor, 2 gordo
    int gruntTimer = 0;
};

struct Particle {
    Vector2 pos{};
    Vector2 vel{};
    float life = 0.0f;
    float maxLife = 1.0f;
    float size = 4.0f;
    Color color = C_RED;
};

struct Pickup {
    Vector2 pos{};
    int kind = 0;  // 0 balas, 1 botiquín
    float life = 18.0f;
    float bob = 0.0f;
};

struct Popup {
    Vector2 pos{};
    std::string text;
    float life = 1.1f;
    Color color = C_WHITE;
};

struct Decoration {
    Vector2 pos{};
    float radius = 30.0f;
    int kind = 0;  // 0 charco, 1 rueda, 2 cono
};

struct Grenade {
    Vector2 pos{};
    Vector2 vel{};
    float life = 0.0f;
};

struct Game {
    GameState state = GameState::Playing;
    float shotgunTimer = 0.0f;

    Vector2 player{ARENA_W / 2.0f, ARENA_H / 2.0f};
    Vector2 face{1.0f, 0.0f};
    float health = 100.0f;
    float ammo = MAG_SIZE;
    int reserve = 60;
    int grenades = 2;
    float fireCooldown = 0.0f;
    float reloadTimer = 0.0f;
    float damageCooldown = 0.0f;
    float dashTimer = 0.0f;
    float dashCooldown = 0.0f;
    float grenadeCooldown = 0.0f;
    Vector2 dashDir{1.0f, 0.0f};
    std::vector<Vector2> afterimages;

    std::vector<Bullet> bullets;
    std::vector<Zombie> zombies;
    std::vector<Particle> particles;
    std::vector<Pickup> pickups;
    std::vector<Popup> popups;
    std::vector<Decoration> decorations;
    std::vector<Grenade> grenadesFly;

    int wave = 1;
    int toSpawn = 0;
    float spawnTimer = 0.0f;
    float waveTimer = 0.0f;
    float bannerTimer = 2.5f;
    int kills = 0;
    int score = 0;
    int bestScore = 0;
    float elapsed = 0.0f;
    float shake = 0.0f;
    float hitFlash = 0.0f;
    bool newRecord = false;
};

// ---------------------------------------------------------------------------
// Creación de contenido
// ---------------------------------------------------------------------------

void addPopup(Game& game, Vector2 pos, const std::string& text, Color color) {
    if (game.popups.size() > 30) game.popups.erase(game.popups.begin());
    game.popups.push_back({pos, text, 1.1f, color});
}

void burst(Game& game, Vector2 pos, Color color, int count, float speed) {
    for (int i = 0; i < count; ++i) {
        if (static_cast<int>(game.particles.size()) >= MAX_PARTICLES) break;
        float angle = randomFloat(0.0f, 6.28318f);
        float magnitude = randomFloat(speed * 0.25f, speed);
        float life = randomFloat(0.3f, 0.9f);
        game.particles.push_back({
            pos,
            {std::cos(angle) * magnitude, std::sin(angle) * magnitude},
            life,
            life,
            randomFloat(2.0f, 5.0f),
            color,
        });
    }
}

Vector2 edgeSpawn() {
    int side = randomInt(0, 3);
    float margin = 40.0f;
    switch (side) {
        case 0: return {randomFloat(margin, ARENA_W - margin), margin};
        case 1: return {ARENA_W - margin, randomFloat(margin, ARENA_H - margin)};
        case 2: return {randomFloat(margin, ARENA_W - margin), ARENA_H - margin};
        default: return {margin, randomFloat(margin, ARENA_H - margin)};
    }
}

void spawnZombie(Game& game, int kind) {
    Vector2 pos = edgeSpawn();
    // Si aparece justo encima del jugador, lo mandamos al borde opuesto.
    if (distanceBetween(pos, game.player) < 220.0f) {
        pos = {ARENA_W - pos.x, ARENA_H - pos.y};
    }
    Zombie z{};
    z.pos = pos;
    z.kind = kind;
    z.wander = randomFloat(0.0f, 6.28f);
    z.gruntTimer = randomInt(2, 9);
    if (kind == 0) {
        z.hp = z.maxHp = 3.0f + game.wave * 0.55f;
        z.speed = 72.0f + game.wave * 2.0f + randomFloat(-8.0f, 8.0f);
        z.radius = 16.0f;
    } else if (kind == 1) {
        z.hp = z.maxHp = 2.0f + game.wave * 0.35f;
        z.speed = 138.0f + game.wave * 3.0f;
        z.radius = 12.0f;
    } else if (kind == 2) {
        z.hp = z.maxHp = 9.0f + game.wave * 1.5f;
        z.speed = 42.0f + game.wave;
        z.radius = 25.0f;
    } else { // 3 explotador: rápido y peta al morir
        z.hp = z.maxHp = 2.5f + game.wave * 0.3f;
        z.speed = 110.0f + game.wave * 2.0f;
        z.radius = 14.0f;
    }
    game.zombies.push_back(z);
}

void startWave(Game& game) {
    game.wave++;
    game.toSpawn = 4 + game.wave * 3;
    game.spawnTimer = 0.0f;
    game.waveTimer = 0.0f;
    game.bannerTimer = 2.2f;
    addPopup(game, game.player, "OLEADA " + std::to_string(game.wave) + "!", C_YELLOW);
    if (game.wave % 4 == 0) { spawnZombie(game,2); spawnZombie(game,2); spawnZombie(game,3); addPopup(game, game.player, "¡MUTANTE!", C_PURPLE); }
}

void resetGame(Game& game) {
    int best = game.bestScore;
    game = Game{};
    game.bestScore = best;
    game.player = {ARENA_W / 2.0f, ARENA_H / 2.0f};
    game.face = {1.0f, 0.0f};
    game.toSpawn = 6;
    game.bannerTimer = 2.5f;
    for (int i = 0; i < 34; ++i) {
        Decoration d{};
        d.pos = {randomFloat(30.0f, ARENA_W - 30.0f), randomFloat(30.0f, ARENA_H - 30.0f)};
        d.radius = randomFloat(12.0f, 46.0f);
        d.kind = randomInt(0, 2);
        game.decorations.push_back(d);
    }
}

// ---------------------------------------------------------------------------
// Actualización
// ---------------------------------------------------------------------------

void shoot(Game& game) {
    Vector2 muzzle{game.player.x + game.face.x * 20.0f,
                   game.player.y + game.face.y * 20.0f};
    int shots = game.shotgunTimer > 0.0f ? 5 : 1;
    for (int i=0;i<shots;i++) {
        float spread = (shots==1)?0.0f:(i-2)*0.12f;
        float cs=std::cos(spread), sn=std::sin(spread);
        Vector2 dir{game.face.x*cs - game.face.y*sn, game.face.x*sn + game.face.y*cs};
        Bullet b{}; b.pos=muzzle; b.vel={dir.x*BULLET_SPEED, dir.y*BULLET_SPEED}; b.life= shots==1?1.5f:0.7f; b.damage=2;
        game.bullets.push_back(b);
    }
    burst(game, muzzle, C_YELLOW, shots==1?3:8, 90.0f);
    game.shake = std::max(game.shake, shots==1?1.5f:3.5f);
}

void throwGrenade(Game& game) {
    if (game.grenades <= 0 || game.grenadeCooldown > 0.0f) return;
    Grenade g{};
    g.pos = {game.player.x + game.face.x * 18.0f, game.player.y + game.face.y * 18.0f};
    g.vel = {game.face.x * 320.0f, game.face.y * 320.0f};
    g.life = 0.9f;
    game.grenadesFly.push_back(g);
    game.grenades--;
    game.grenadeCooldown = GRENADE_COOLDOWN;
    addPopup(game, game.player, "GRANADA!", C_ORANGE);
}

void reload(Game& game) {
    if (game.reloadTimer > 0.0f || game.ammo >= MAG_SIZE || game.reserve <= 0) return;
    game.reloadTimer = RELOAD_TIME;
    addPopup(game, game.player, "recargando...", C_CYAN);
}

void updatePlayer(Game& game, float dt, Vector2 aim, bool demo) {
    game.shotgunTimer = std::max(0.0f, game.shotgunTimer - dt);
    game.fireCooldown = std::max(0.0f, game.fireCooldown - dt);
    game.damageCooldown = std::max(0.0f, game.damageCooldown - dt);
    game.dashCooldown = std::max(0.0f, game.dashCooldown - dt);
    game.grenadeCooldown = std::max(0.0f, game.grenadeCooldown - dt);
    game.shake = std::max(0.0f, game.shake - dt * 10.0f);
    game.hitFlash = std::max(0.0f, game.hitFlash - dt * 2.5f);

    Vector2 move{0.0f, 0.0f};
    if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)) move.y -= 1.0f;
    if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN)) move.y += 1.0f;
    if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT)) move.x -= 1.0f;
    if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) move.x += 1.0f;
    move = normalized(move);

    // Modo demo: el juego se juega solo para pruebas visuales. Huye del
    // zombi más cercano, apunta a él y dispara sin piedad.
    if (demo) {
        Vector2 nearest = {ARENA_W / 2.0f, ARENA_H / 2.0f};
        float best = 1.0e9f;
        for (const Zombie& z : game.zombies) {
            float d = distanceBetween(z.pos, game.player);
            if (d < best) { best = d; nearest = z.pos; }
        }
        if (best < 1.0e9f) {
            aim = nearest;
            move = direction(nearest, game.player);
            if (best > 170.0f) move = direction(game.player, nearest);
        } else {
            move = direction(game.player, {ARENA_W / 2.0f, ARENA_H / 2.0f});
        }
    }

    if (IsKeyPressed(KEY_SPACE) && game.dashCooldown <= 0.0f && length(move) > 0.0f) {
        game.dashTimer = DASH_TIME;
        game.dashCooldown = DASH_COOLDOWN;
        game.dashDir = move;
        addPopup(game, game.player, "¡FUUUUSH!", C_CYAN);
    }

    Vector2 velocity = scaled(move, game.dashTimer > 0.0f ? DASH_SPEED : PLAYER_SPEED);
    if (game.dashTimer > 0.0f) {
        game.dashTimer -= dt;
        velocity = scaled(game.dashDir, DASH_SPEED);
        if (game.afterimages.size() < 12) game.afterimages.push_back(game.player);
    }
    game.player.x = clampf(game.player.x + velocity.x * dt, PLAYER_RADIUS, ARENA_W - PLAYER_RADIUS);
    game.player.y = clampf(game.player.y + velocity.y * dt, PLAYER_RADIUS, ARENA_H - PLAYER_RADIUS);

    game.face = direction(game.player, aim);
    if (length(game.face) < 0.01f) game.face = {1.0f, 0.0f};

    if (IsKeyPressed(KEY_R) || (demo && game.ammo <= 0.0f && game.reloadTimer <= 0.0f)) {
        reload(game);
    }
    if (IsKeyPressed(KEY_G) || (demo && game.grenades > 0 && randomInt(0, 240) == 0 && game.zombies.size() > 6)) {
        throwGrenade(game);
    }
    if (demo || IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsKeyDown(KEY_F)) {
        if (game.reloadTimer <= 0.0f && game.fireCooldown <= 0.0f) {
            if (game.ammo > 0) {
                shoot(game);
                game.ammo -= 1.0f;
                game.fireCooldown = FIRE_INTERVAL;
            } else {
                reload(game);
            }
        }
    }

    if (game.reloadTimer > 0.0f) {
        game.reloadTimer -= dt;
        if (game.reloadTimer <= 0.0f) {
            int need = MAG_SIZE - static_cast<int>(game.ammo);
            int taken = std::min(need, game.reserve);
            game.ammo += taken;
            game.reserve -= taken;
            addPopup(game, game.player, "listo", C_GREEN);
        }
    }
}

void updateZombies(Game& game, float dt) {
    for (size_t i = 0; i < game.zombies.size();) {
        Zombie& z = game.zombies[i];
        z.flash = std::max(0.0f, z.flash - dt * 4.0f);
        z.gruntTimer--;
        if (z.gruntTimer <= 0) {
            z.gruntTimer = randomInt(180, 600);
            if (distanceBetween(z.pos, game.player) < 260.0f && randomInt(0, 3) == 0) {
                addPopup(game, {z.pos.x, z.pos.y - z.radius - 10.0f}, "GRR", C_GREY);
            }
        }

        Vector2 dir = direction(z.pos, game.player);
        // Separación cutre pero eficaz para que no se apilen todos en un punto.
        for (const Zombie& other : game.zombies) {
            if (&other == &z) continue;
            float d = distanceBetween(z.pos, other.pos);
            float wanted = z.radius + other.radius;
            if (d > 0.001f && d < wanted) {
                dir.x += (z.pos.x - other.pos.x) / d * 0.9f;
                dir.y += (z.pos.y - other.pos.y) / d * 0.9f;
            }
        }
        z.wander += dt;
        dir.x += std::sin(z.wander * 2.0f) * 0.06f;
        dir.y += std::cos(z.wander * 1.7f) * 0.06f;
        dir = normalized(dir);
        z.face = dir;
        z.pos.x = clampf(z.pos.x + dir.x * z.speed * dt, z.radius, ARENA_W - z.radius);
        z.pos.y = clampf(z.pos.y + dir.y * z.speed * dt, z.radius, ARENA_H - z.radius);

        if (z.hp <= 0.0f) {
            game.kills++;
            int value = z.kind == 2 ? 150 : (z.kind == 1 ? 75 : (z.kind == 3 ? 90 : 50));
            game.score += value + game.wave * 5;
            burst(game, z.pos, z.kind == 3 ? C_ORANGE : C_RED, z.kind == 2 ? 26 : 14, 220.0f);
            if (z.kind == 3) { // explosión al morir
                game.shake = std::max(game.shake, 5.0f);
                for (Zombie& o : game.zombies) { if (&o!=&z && distanceBetween(o.pos,z.pos)<80.0f) o.hp -= 3.0f; }
                if (distanceBetween(z.pos, game.player) < 80.0f) { game.health -= 10.0f; game.hitFlash = 0.6f; }
            }
            if (randomInt(0, 9) < 4) {
                Pickup p{}; p.pos = z.pos; int r = randomInt(0, 10);
                p.kind = (r==0)?3 : (r==1)?2 : (r<4?1:0);
                game.pickups.push_back(p);
            }
            game.zombies.erase(game.zombies.begin() + static_cast<long>(i));
            continue;
        }

        float d = distanceBetween(z.pos, game.player);
        if (d < z.radius + PLAYER_RADIUS && game.damageCooldown <= 0.0f) {
            int damage = z.kind == 2 ? 22 : (z.kind == 1 ? 9 : 12);
            game.health -= damage;
            game.damageCooldown = HIT_COOLDOWN;
            game.shake = 9.0f;
            game.hitFlash = 1.0f;
            burst(game, game.player, C_RED, 10, 180.0f);
            addPopup(game, game.player, "¡ME HA MORDIDO! -" + std::to_string(damage), C_RED);
            Vector2 push = direction(game.player, z.pos);
            game.player.x = clampf(game.player.x + push.x * 26.0f, PLAYER_RADIUS, ARENA_W - PLAYER_RADIUS);
            game.player.y = clampf(game.player.y + push.y * 26.0f, PLAYER_RADIUS, ARENA_H - PLAYER_RADIUS);
            if (game.health <= 0.0f) {
                game.health = 0.0f;
                game.state = GameState::GameOver;
                game.newRecord = game.score > game.bestScore;
                if (game.newRecord) game.bestScore = game.score;
                ShowCursor();
                return;
            }
        }

        ++i;
    }
}

void updateBullets(Game& game, float dt) {
    for (size_t i = 0; i < game.bullets.size();) {
        Bullet& b = game.bullets[i];
        b.pos.x += b.vel.x * dt;
        b.pos.y += b.vel.y * dt;
        b.life -= dt;
        bool consumed = b.life <= 0.0f || b.pos.x < 0 || b.pos.y < 0 ||
                        b.pos.x > ARENA_W || b.pos.y > ARENA_H;

        if (!consumed) {
            for (Zombie& z : game.zombies) {
                if (distanceBetween(b.pos, z.pos) < z.radius + 4.0f) {
                    z.hp -= b.damage;
                    z.flash = 1.0f;
                    burst(game, b.pos, C_RED, 5, 110.0f);
                    consumed = true;
                    break;
                }
            }
        }
        if (consumed) {
            game.bullets.erase(game.bullets.begin() + static_cast<long>(i));
        } else {
            ++i;
        }
    }
}

void explode(Game& game, Vector2 pos) {
    burst(game, pos, C_ORANGE, 28, 320.0f);
    burst(game, pos, C_YELLOW, 16, 220.0f);
    game.shake = std::max(game.shake, 12.0f);
    for (Zombie& z : game.zombies) {
        float d = distanceBetween(z.pos, pos);
        if (d < 120.0f) {
            z.hp -= 8.0f - d * 0.04f;
            z.flash = 1.0f;
        }
    }
}

void updateGrenades(Game& game, float dt) {
    for (size_t i = 0; i < game.grenadesFly.size();) {
        Grenade& g = game.grenadesFly[i];
        g.pos.x = clampf(g.pos.x + g.vel.x * dt, 10.0f, ARENA_W - 10.0f);
        g.pos.y = clampf(g.pos.y + g.vel.y * dt, 10.0f, ARENA_H - 10.0f);
        g.vel.x *= 0.96f; g.vel.y *= 0.96f;
        g.life -= dt;
        if (g.life <= 0.0f) { explode(game, g.pos); game.grenadesFly.erase(game.grenadesFly.begin()+static_cast<long>(i)); }
        else ++i;
    }
}

void updateEffects(Game& game, float dt) {
    updateGrenades(game, dt);
    for (size_t i = 0; i < game.particles.size();) {
        Particle& p = game.particles[i];
        p.pos.x += p.vel.x * dt;
        p.pos.y += p.vel.y * dt;
        p.vel.x *= 0.94f;
        p.vel.y *= 0.94f;
        p.life -= dt;
        if (p.life <= 0.0f) {
            game.particles.erase(game.particles.begin() + static_cast<long>(i));
        } else {
            ++i;
        }
    }
    for (size_t i = 0; i < game.popups.size();) {
        game.popups[i].life -= dt;
        game.popups[i].pos.y -= dt * 24.0f;
        if (game.popups[i].life <= 0.0f) {
            game.popups.erase(game.popups.begin() + static_cast<long>(i));
        } else {
            ++i;
        }
    }
    for (size_t i = 0; i < game.pickups.size();) {
        Pickup& p = game.pickups[i];
        p.life -= dt;
        p.bob += dt * 4.0f;
        if (distanceBetween(p.pos, game.player) < PLAYER_RADIUS + 18.0f) {
            if (p.kind == 0) {
                game.reserve += 36; addPopup(game, game.player, "+36 balas", C_YELLOW);
            } else if (p.kind == 1) {
                game.health = std::min(100.0f, game.health + 30.0f); addPopup(game, game.player, "+30 vida", C_GREEN);
            } else if (p.kind == 2) {
                game.grenades = std::min(5, game.grenades + 1); addPopup(game, game.player, "+1 granada", C_ORANGE);
            } else {
                game.shotgunTimer = 10.0f; addPopup(game, game.player, "¡ESCOPETA!", C_CYAN);
            }
            burst(game, p.pos, p.kind == 0 ? C_YELLOW : C_GREEN, 8, 100.0f);
            game.pickups.erase(game.pickups.begin() + static_cast<long>(i));
            continue;
        }
        if (p.life <= 0.0f) {
            game.pickups.erase(game.pickups.begin() + static_cast<long>(i));
        } else {
            ++i;
        }
    }
    if (!game.afterimages.empty()) {
        static float timer = 0.0f;
        timer += dt;
        if (timer > 0.05f) {
            game.afterimages.clear();
            timer = 0.0f;
        }
    }
}

void update(Game& game, float dt, Vector2 aim, bool demo) {
    game.elapsed += dt;
    game.bannerTimer = std::max(0.0f, game.bannerTimer - dt);

    updatePlayer(game, dt, aim, demo);
    if (game.state != GameState::Playing) return;
    // daño tóxico
    Vector2 tox[3]={{400,350},{1400,900},{900,1100}}; float rad[3]={70,90,60};
    for(int i=0;i<3;i++) if(distanceBetween(game.player,tox[i])<rad[i]) { game.health -= 8.0f*dt; game.hitFlash=std::max(game.hitFlash,0.2f); if(game.health<=0){game.health=0; game.state=GameState::GameOver; game.newRecord=game.score>game.bestScore; if(game.newRecord) game.bestScore=game.score; ShowCursor(); return;} }

    if (game.toSpawn > 0) {
        game.spawnTimer -= dt;
        if (game.spawnTimer <= 0.0f) {
            int roll = randomInt(0, 99);
            int kind = (roll < 18 && game.wave >= 2) ? 1 :
                       (roll < 30 && game.wave >= 3) ? 2 :
                       (roll < 36 && game.wave >= 4) ? 3 : 0;
            spawnZombie(game, kind);
            game.toSpawn--;
            game.spawnTimer = randomFloat(0.18f, 0.55f);
        }
    }

    updateZombies(game, dt);
    updateBullets(game, dt);
    updateEffects(game, dt);

    game.waveTimer += dt;
    if (game.waveTimer >= WAVE_INTERVAL) startWave(game);
}

// ---------------------------------------------------------------------------
// Dibujo
// ---------------------------------------------------------------------------

void drawWorld(const Game& game, const Camera2D& camera) {
    BeginMode2D(camera);

    // Suelo a cuadros cutres.
    constexpr int cell = 100;
    for (int y = 0; y < ARENA_H; y += cell) {
        for (int x = 0; x < ARENA_W; x += cell) {
            bool alt = ((x / cell) + (y / cell)) % 2 == 0;
            DrawRectangle(x, y, cell, cell, alt ? C_FLOOR_A : C_FLOOR_B);
        }
    }
    // Laboratorio
    DrawRectangleLinesEx({0, 0, ARENA_W, ARENA_H}, 8, C_DARKGREY);
    // charcos tóxicos fijos
    DrawCircleV({400,350}, 70, withAlpha(C_GREEN,0.25f));
    DrawCircleV({1400,900}, 90, withAlpha(C_GREEN,0.25f));
    DrawCircleV({900,1100}, 60, withAlpha(C_GREEN,0.25f));
    for (int x = 0; x < ARENA_W; x += 140) {
        DrawLine(x, 0, x, 22, C_YELLOW);
        DrawLine(x, ARENA_H, x, ARENA_H - 22, C_YELLOW);
    }

    for (const Decoration& d : game.decorations) {
        if (d.kind == 0) {
            DrawCircleV(d.pos, d.radius, C_PUDDLE);
            DrawCircleLines(static_cast<int>(d.pos.x), static_cast<int>(d.pos.y),
                            d.radius, withAlpha(C_CYAN, 0.25f));
        } else if (d.kind == 1) {
            DrawRing(d.pos, d.radius * 0.55f, d.radius, 0.0f, 360.0f, 24, C_DARKGREY);
            DrawCircleV(d.pos, d.radius * 0.5f, C_BG);
        } else {
            DrawTriangle({d.pos.x, d.pos.y - d.radius},
                         {d.pos.x - d.radius * 0.7f, d.pos.y + d.radius * 0.6f},
                         {d.pos.x + d.radius * 0.7f, d.pos.y + d.radius * 0.6f}, C_ORANGE);
            DrawRectangle(static_cast<int>(d.pos.x - d.radius * 0.35f),
                          static_cast<int>(d.pos.y), static_cast<int>(d.radius * 0.7f),
                          static_cast<int>(d.radius * 0.6f), C_WHITE);
        }
    }

    for (const Pickup& p : game.pickups) {
        float bob = std::sin(p.bob) * 4.0f;
        Vector2 pos{p.pos.x, p.pos.y + bob};
        float alpha = p.life < 3.0f ? 0.35f + 0.65f * std::fabs(std::sin(p.life * 8.0f)) : 1.0f;
        if (p.kind == 0) { DrawRectangleRec({pos.x - 11, pos.y - 8, 22, 16}, withAlpha(C_YELLOW, alpha)); DrawText("M", static_cast<int>(pos.x - 3), static_cast<int>(pos.y - 7), 10, withAlpha(C_BG, alpha)); }
        else if (p.kind == 1) { DrawRectangleRec({pos.x - 10, pos.y - 10, 20, 20}, withAlpha(C_WHITE, alpha)); DrawRectangleRec({pos.x - 3, pos.y - 7, 6, 14}, withAlpha(C_RED, alpha)); DrawRectangleRec({pos.x - 7, pos.y - 3, 14, 6}, withAlpha(C_RED, alpha)); }
        else if (p.kind == 2) { DrawCircleV(pos, 10.0f, withAlpha(C_ORANGE, alpha)); DrawText("G", static_cast<int>(pos.x - 4), static_cast<int>(pos.y - 6), 12, withAlpha(C_BG, alpha)); }
        else { DrawRectangleRec({pos.x-12,pos.y-8,24,16}, withAlpha(C_CYAN, alpha)); DrawText("S", (int)pos.x-4,(int)pos.y-6,12, withAlpha(C_BG,alpha)); }
    }
    for (const Grenade& g : game.grenadesFly) {
        DrawCircleV(g.pos, 6.0f, C_ORANGE);
        DrawCircleLines(static_cast<int>(g.pos.x), static_cast<int>(g.pos.y), 8.0f, C_YELLOW);
    }

    for (const Particle& p : game.particles) {
        DrawRectangle(static_cast<int>(p.pos.x - p.size / 2),
                      static_cast<int>(p.pos.y - p.size / 2),
                      static_cast<int>(p.size), static_cast<int>(p.size),
                      withAlpha(p.color, p.life / p.maxLife));
    }

    for (const Bullet& b : game.bullets) {
        Vector2 tail{b.pos.x - b.vel.x * 0.018f, b.pos.y - b.vel.y * 0.018f};
        DrawLineV(tail, b.pos, C_YELLOW);
        DrawCircleV(b.pos, 3.0f, C_WHITE);
    }

    for (const Zombie& z : game.zombies) {
        Color body = z.kind == 1 ? C_YELLOW : (z.kind == 2 ? C_PURPLE : (z.kind == 3 ? C_ORANGE : C_GREEN));
        if (z.flash > 0.0f) body = C_WHITE;
        DrawRectangleRec({z.pos.x - z.radius, z.pos.y - z.radius,
                          z.radius * 2.0f, z.radius * 2.0f}, body);
        // Ojos inexpresivos que miran al jugador.
        float ex = z.face.x * z.radius * 0.35f;
        float ey = z.face.y * z.radius * 0.35f;
        DrawCircleV({z.pos.x - 5.0f + ex, z.pos.y - 3.0f + ey}, 2.4f, C_RED);
        DrawCircleV({z.pos.x + 5.0f + ex, z.pos.y - 3.0f + ey}, 2.4f, C_RED);
        // Barra de vida solo si está herido.
        if (z.hp < z.maxHp) {
            float w = z.radius * 2.0f;
            DrawRectangle(static_cast<int>(z.pos.x - z.radius),
                          static_cast<int>(z.pos.y - z.radius - 8), static_cast<int>(w), 4, C_DARKGREY);
            DrawRectangle(static_cast<int>(z.pos.x - z.radius),
                          static_cast<int>(z.pos.y - z.radius - 8),
                          static_cast<int>(w * clampf(z.hp / z.maxHp, 0.0f, 1.0f)), 4, C_RED);
        }
    }

    for (const Vector2& ghost : game.afterimages) {
        DrawCircleV(ghost, PLAYER_RADIUS, withAlpha(C_CYAN, 0.18f));
    }

    // Jugador: un círculo con una pipa apuntando al ratón.
    DrawCircleV(game.player, PLAYER_RADIUS + 2.0f, C_DARKGREY);
    DrawCircleV(game.player, PLAYER_RADIUS, C_CYAN);
    Vector2 muzzle{game.player.x + game.face.x * 24.0f,
                   game.player.y + game.face.y * 24.0f};
    DrawLineV(game.player, muzzle, C_WHITE);
    DrawCircleV(muzzle, 4.0f, C_YELLOW);
    DrawCircleV({game.player.x, game.player.y - 3.0f}, 2.0f, C_BG);

    for (const Popup& popup : game.popups) {
        int fontSize = 14;
        int w = MeasureText(popup.text.c_str(), fontSize);
        DrawText(popup.text.c_str(), static_cast<int>(popup.pos.x - w / 2.0f),
                 static_cast<int>(popup.pos.y), fontSize,
                 withAlpha(popup.color, popup.life / 1.1f));
    }

    EndMode2D();
}

void drawBar(int x, int y, int width, int height, float ratio, Color fill, const char* label) {
    DrawRectangle(x, y, width, height, C_DARKGREY);
    DrawRectangle(x, y, static_cast<int>(width * clampf(ratio, 0.0f, 1.0f)), height, fill);
    DrawRectangleLines(x, y, width, height, C_WHITE);
    DrawText(label, x + 6, y + height + 4, 11, C_GREY);
}

void drawHUD(const Game& game) {
    DrawRectangle(0, 0, GetScreenWidth(), 68, withAlpha(C_BG, 0.82f));
    DrawText("ZOMBIE CHAPUZA 5: LABORATORIO", 14, 8, 20, C_WHITE);
    DrawText("ciencia de garaje. mutantes. qué podía salir mal.", 16, 38, 11, C_GREY);

    int right = GetScreenWidth() - 14;
    std::string wave = "OLEADA " + std::to_string(game.wave);
    DrawText(wave.c_str(), right - MeasureText(wave.c_str(), 20), 8, 20, C_YELLOW);
    std::string info = "bajas " + std::to_string(game.kills) + "   puntos " +
                       std::to_string(game.score) + "   " +
                       std::to_string(static_cast<int>(game.elapsed)) + "s";
    DrawText(info.c_str(), right - MeasureText(info.c_str(), 12), 38, 12, C_GREY);

    drawBar(270, 12, 190, 16, game.health / 100.0f,
            game.health > 35.0f ? C_GREEN : C_RED, "VIDA");
    drawBar(480, 12, 120, 16,
            game.reloadTimer > 0.0f ? 1.0f - game.reloadTimer / RELOAD_TIME : game.ammo / MAG_SIZE,
            game.reloadTimer > 0.0f ? C_CYAN : C_YELLOW,
            game.reloadTimer > 0.0f ? "RECARGANDO" : "CARBONILLOS");

    std::string ammo = std::to_string(static_cast<int>(game.ammo)) + "/" +
                       std::to_string(game.reserve) + "  G:" + std::to_string(game.grenades);
    DrawText(ammo.c_str(), 615, 12, 18, C_WHITE);
    std::string dash = game.dashCooldown <= 0.0f ? "DASH LISTO" : "dash...";
    DrawText(dash.c_str(), 615, 38, 11, game.dashCooldown <= 0.0f ? C_CYAN : C_DARKGREY);

    DrawText("WASD mover  ·  ratón apuntar  ·  clic/F disparar  ·  R recargar  ·  ESPACIO dash  ·  G granada  ·  P pausa",
             14, GetScreenHeight() - 24, 12, C_GREY);

    // Punto de mira casero.
    Vector2 mouse = GetMousePosition();
    DrawLine(mouse.x - 12, mouse.y, mouse.x - 4, mouse.y, C_RED);
    DrawLine(mouse.x + 4, mouse.y, mouse.x + 12, mouse.y, C_RED);
    DrawLine(mouse.x, mouse.y - 12, mouse.x, mouse.y - 4, C_RED);
    DrawLine(mouse.x, mouse.y + 4, mouse.x, mouse.y + 12, C_RED);
    DrawCircle(mouse.x, mouse.y, 1, C_WHITE);

    if (game.bannerTimer > 0.0f) {
        float alpha = clampf(game.bannerTimer, 0.0f, 1.0f);
        const char* text = "LLEGA LA OLEADA";
        int size = 34;
        int w = MeasureText(text, size);
        DrawText(text, GetScreenWidth() / 2 - w / 2, GetScreenHeight() / 2 - 70, size,
                 withAlpha(C_YELLOW, alpha));
    }

    if (game.hitFlash > 0.0f) {
        DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(),
                      withAlpha(C_RED, game.hitFlash * 0.18f));
    }
}

void drawPause() {
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), withAlpha(C_BG, 0.75f));
    const char* text = "PAUSA (come pipas)";
    int w = MeasureText(text, 34);
    DrawText(text, GetScreenWidth() / 2 - w / 2, GetScreenHeight() / 2 - 40, 34, C_YELLOW);
    text = "P para volver al lío";
    w = MeasureText(text, 16);
    DrawText(text, GetScreenWidth() / 2 - w / 2, GetScreenHeight() / 2 + 20, 16, C_WHITE);
}

void drawGameOver(const Game& game) {
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), withAlpha(C_BG, 0.86f));
    const char* title = "TE HAN COMIDO";
    int w = MeasureText(title, 48);
    DrawText(title, GetScreenWidth() / 2 - w / 2, GetScreenHeight() / 2 - 130, 48, C_RED);

    std::vector<std::string> lines = {
        "Oleada alcanzada: " + std::to_string(game.wave),
        "Zombis eliminados: " + std::to_string(game.kills),
        "Puntos: " + std::to_string(game.score) + (game.newRecord ? "  (NUEVO RECORD)" : ""),
        "Récord: " + std::to_string(game.bestScore),
        "Sobrevivido: " + std::to_string(static_cast<int>(game.elapsed)) + " segundos",
    };
    for (size_t i = 0; i < lines.size(); ++i) {
        int lw = MeasureText(lines[i].c_str(), 18);
        DrawText(lines[i].c_str(), GetScreenWidth() / 2 - lw / 2,
                 GetScreenHeight() / 2 - 50 + static_cast<int>(i) * 28, 18, C_WHITE);
    }
    const char* hint = "R o ENTER: otra vez (y otra)   ·   ESC: salir";
    int hw = MeasureText(hint, 16);
    DrawText(hint, GetScreenWidth() / 2 - hw / 2, GetScreenHeight() / 2 + 90, 16, C_YELLOW);
}

}  // namespace

int main(int argc, char** argv) {
    bool demo = false;
    std::string screenshotPath;
    float demoLimit = 9.0f;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--demo") demo = true;
        else if (arg == "--screenshot" && i + 1 < argc) screenshotPath = argv[++i];
        else if (arg == "--demo-seconds" && i + 1 < argc) demoLimit = std::stof(argv[++i]);
    }

    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
    InitWindow(1100, 760, "Zombie Chapuza 5: El Laboratorio · Aqua Campanis");
    if (!IsWindowReady()) {
        std::fprintf(stderr, "No se pudo abrir la ventana (revisa DISPLAY / WAYLAND_DISPLAY)\n");
        return 1;
    }
    SetTargetFPS(60);
    HideCursor();

    Game game;
    resetGame(game);
    float demoClock = 0.0f;
    bool takeShot = false;

    while (!WindowShouldClose()) {
        float dt = std::min(GetFrameTime(), 0.05f);

        if (demo) {
            demoClock += dt;
            if (game.state == GameState::GameOver) resetGame(game);
            if (demoClock > 3.0f && !screenshotPath.empty()) takeShot = true;
            if (demoClock > demoLimit) break;
        }

        if (game.state == GameState::GameOver) {
            if (!demo && (IsKeyPressed(KEY_R) || IsKeyPressed(KEY_ENTER))) {
                resetGame(game);
                HideCursor();
            }
            if (IsKeyPressed(KEY_ESCAPE)) break;
        } else if (IsKeyPressed(KEY_P)) {
            game.state = game.state == GameState::Paused ? GameState::Playing : GameState::Paused;
        } else if (game.state == GameState::Playing) {
            Vector2 mouse = GetMousePosition();
            Camera2D camera{};
            camera.target = game.player;
            camera.offset = {static_cast<float>(GetScreenWidth()) / 2.0f,
                             static_cast<float>(GetScreenHeight()) / 2.0f};
            camera.zoom = 1.0f;
            Vector2 aim = GetScreenToWorld2D(mouse, camera);
            update(game, dt, aim, demo);
        }

        Camera2D camera{};
        camera.target = game.player;
        float jitterX = game.shake > 0.0f ? randomFloat(-game.shake, game.shake) : 0.0f;
        float jitterY = game.shake > 0.0f ? randomFloat(-game.shake, game.shake) : 0.0f;
        camera.offset = {static_cast<float>(GetScreenWidth()) / 2.0f + jitterX,
                         static_cast<float>(GetScreenHeight()) / 2.0f + jitterY};
        camera.zoom = 1.0f;

        BeginDrawing();
        ClearBackground(C_BG);
        drawWorld(game, camera);
        drawHUD(game);
        if (game.state == GameState::Paused) drawPause();
        if (game.state == GameState::GameOver) drawGameOver(game);
        EndDrawing();

        if (takeShot) {
            TakeScreenshot(screenshotPath.c_str());
            takeShot = false;
            screenshotPath.clear();
        }
    }

    if (demo) {
        std::printf("demo: oleada=%d bajas=%d puntos=%d tiempo=%.1fs\n",
                    game.wave, game.kills, game.score, game.elapsed);
    }

    CloseWindow();
    return 0;
}
