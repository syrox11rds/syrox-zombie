#include "raylib.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace {
constexpr int SCREEN_W = 1280;
constexpr int SCREEN_H = 800;
constexpr float ZERO_PI = 3.14159265358979323846f;

float Clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }
float Length(Vector2 v) { return std::sqrt(v.x*v.x + v.y*v.y); }
Vector2 Normalize(Vector2 v) {
    const float len = Length(v);
    return len > 0.001f ? Vector2{v.x/len, v.y/len} : Vector2{0,0};
}
Vector2 Add(Vector2 a, Vector2 b) { return {a.x+b.x, a.y+b.y}; }
Vector2 Sub(Vector2 a, Vector2 b) { return {a.x-b.x, a.y-b.y}; }
Vector2 Mul(Vector2 a, float s) { return {a.x*s, a.y*s}; }
float Distance(Vector2 a, Vector2 b) { return Length(Sub(a,b)); }

enum class WeaponId { Glock, AK };
struct Weapon {
    const char* name;
    int magSize;
    int damage;
    float fireDelay;
    int ammo;
    int reserve;
    int spareMagazines;
    float reloadDuration;
    float reloadTimer = 0.0f;
    float fireTimer = 0.0f;
    bool reloading = false;
};
struct Zombie {
    Vector2 pos{};
    float radius = 20;
    float hp = 100;
    float maxHp = 100;
    float speed = 60;
    float damage = 5;
    float attackCooldown = 0.0f;
    int type = 1;
    bool alive = true;
};
struct Bullet {
    Vector2 pos{};
    Vector2 velocity{};
    float life = 0.8f;
    int damage = 8;
    bool alive = true;
};

Weapon MakeGlock() { return {"GLOCK 17",17,8,0.22f,17,51,3,1.15f}; }
Weapon MakeAK() { return {"AK-47",30,15,0.095f,30,90,3,1.65f}; }

Zombie MakeZombie(int type, Vector2 p) {
    Zombie z;
    z.pos = p; z.type = type;
    if (type == 0) { z.radius=15; z.hp=z.maxHp=80; z.speed=100; z.damage=3; }
    else if (type == 1) { z.radius=20; z.hp=z.maxHp=100; z.speed=62; z.damage=5; }
    else { z.radius=29; z.hp=z.maxHp=200; z.speed=34; z.damage=10; }
    return z;
}
void DrawBar(float x, float y, float w, float h, float value, Color fill, Color back) {
    DrawRectangle((int)x,(int)y,(int)w,(int)h,back);
    DrawRectangle((int)x,(int)y,(int)(w*Clamp01(value)),(int)h,fill);
    DrawRectangleLines((int)x,(int)y,(int)w,(int)h,Color{20,20,20,220});
}
}

int main() {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(SCREEN_W, SCREEN_H, "ZERO // ZOMBIE ROGUELIKE");
    SetTargetFPS(144);
    SetExitKey(KEY_NULL);

    Vector2 player{SCREEN_W/2.0f, SCREEN_H/2.0f};
    constexpr float playerRadius = 17.0f;
    float health = 70.0f, armor = 45.0f;
    Weapon weapons[2] = {MakeGlock(), MakeAK()};
    int selected = 0;
    std::vector<Zombie> zombies;
    std::vector<Bullet> bullets;
    int wave = 1, kills = 0;
    float spawnTimer = 0.0f;
    float damageFlash = 0.0f;
    bool gameOver = false;

    auto spawnWave = [&]() {
        // Exactly three archetypes per wave: one thin, one regular, one heavy.
        for (int type=0; type<3; ++type) {
            const float a = (2.0f*ZERO_PI*type/3.0f) + GetRandomValue(-20,20)*0.01f;
            const float r = (float)GetRandomValue(300,380);
            Vector2 p{player.x+std::cos(a)*r, player.y+std::sin(a)*r};
            p.x = std::clamp(p.x, 40.0f, (float)GetScreenWidth()-40.0f);
            p.y = std::clamp(p.y, 90.0f, (float)GetScreenHeight()-40.0f);
            zombies.push_back(MakeZombie(type,p));
        }
    };
    spawnWave();

    while (!WindowShouldClose()) {
        const float dt = std::min(GetFrameTime(),0.033f);
        const int sw=GetScreenWidth(), sh=GetScreenHeight();
        Weapon& gun=weapons[selected];
        damageFlash=std::max(0.0f,damageFlash-dt*2.0f);
        gun.fireTimer=std::max(0.0f,gun.fireTimer-dt);

        if (!gameOver) {
            Vector2 move{0,0};
            if (IsKeyDown(KEY_W)) move.y-=1;
            if (IsKeyDown(KEY_S)) move.y+=1;
            if (IsKeyDown(KEY_A)) move.x-=1;
            if (IsKeyDown(KEY_D)) move.x+=1;
            move=Normalize(move);
            player=Add(player,Mul(move,235.0f*dt));
            player.x=std::clamp(player.x,playerRadius,(float)sw-playerRadius);
            player.y=std::clamp(player.y,78.0f,(float)sh-playerRadius);

            if (IsKeyPressed(KEY_ONE)) selected=0;
            if (IsKeyPressed(KEY_TWO)) selected=1;
            Weapon& active=weapons[selected];
            if (IsKeyPressed(KEY_R) && !active.reloading && active.ammo<active.magSize && active.reserve>0) {
                active.reloading=true; active.reloadTimer=active.reloadDuration;
            }
            if (active.reloading) {
                active.reloadTimer-=dt;
                if (active.reloadTimer<=0) {
                    const int take=std::min(active.magSize-active.ammo,active.reserve);
                    active.ammo+=take; active.reserve-=take; active.reloading=false;
                    active.spareMagazines=active.reserve/active.magSize;
                }
            }
            if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && !active.reloading && active.fireTimer<=0 && active.ammo>0) {
                Vector2 aim=Normalize(Sub(GetMousePosition(),player));
                if (Length(aim)>0.1f) {
                    bullets.push_back({Add(player,Mul(aim,24)),Mul(aim,720),0.9f,active.damage,true});
                    active.ammo--; active.fireTimer=active.fireDelay;
                }
            }

            for (auto& b:bullets) if (b.alive) {
                b.pos=Add(b.pos,Mul(b.velocity,dt)); b.life-=dt;
                if (b.life<=0 || b.pos.x<0 || b.pos.y<0 || b.pos.x>sw || b.pos.y>sh) b.alive=false;
                for (auto& z:zombies) if (b.alive && z.alive && Distance(b.pos,z.pos)<z.radius+4) {
                    z.hp-=b.damage; b.alive=false;
                    if (z.hp<=0) { z.alive=false; kills++; }
                }
            }
            for (auto& z:zombies) if (z.alive) {
                Vector2 dir=Normalize(Sub(player,z.pos));
                z.pos=Add(z.pos,Mul(dir,z.speed*dt));
                z.attackCooldown=std::max(0.0f,z.attackCooldown-dt);
                if (Distance(player,z.pos)<playerRadius+z.radius+3 && z.attackCooldown<=0) {
                    float remaining=z.damage;
                    const float absorbed=std::min(armor,remaining);
                    armor-=absorbed; remaining-=absorbed;
                    health=std::max(0.0f,health-remaining);
                    z.attackCooldown=0.85f; damageFlash=0.55f;
                    if (health<=0) gameOver=true;
                }
            }
            bullets.erase(std::remove_if(bullets.begin(),bullets.end(),[](const Bullet& b){return !b.alive;}),bullets.end());
            zombies.erase(std::remove_if(zombies.begin(),zombies.end(),[](const Zombie& z){return !z.alive;}),zombies.end());
            if (zombies.empty()) { wave++; spawnWave(); }
        }

        BeginDrawing();
        ClearBackground(Color{27,31,32,255});
        // Subtle arena grid
        for (int x=0;x<sw;x+=48) DrawLine(x,72,x,sh,Color{38,44,43,255});
        for (int y=72;y<sh;y+=48) DrawLine(0,y,sw,y,Color{38,44,43,255});
        DrawRectangle(0,0,sw,68,Color{15,18,19,255});
        DrawText("ZERO // DEAD ZONE",20,17,25,RAYWHITE);
        DrawText(TextFormat("WAVE %d   |   KILLS %d",wave,kills),sw/2-80,25,17,Color{205,211,205,255});

        // Player HUD
        DrawText("HP",20,82,15,RAYWHITE);
        DrawBar(55,83,220,17,health/100.0f,RED,Color{65,35,35,255});
        DrawText(TextFormat("%02.0f / 100",health),285,83,15,RAYWHITE);
        DrawText("ARMOR",20,108,14,Color{205,205,205,255});
        DrawBar(75,109,200,13,armor/100.0f,Color{165,170,175,255},Color{55,58,62,255});
        DrawText(TextFormat("%02.0f / 100",armor),285,108,14,Color{210,210,210,255});

        // Bullets and zombies
        for (const auto& b:bullets) DrawCircleV(b.pos,3,Color{255,220,120,255});
        for (const auto& z:zombies) {
            Color body = z.type==0 ? Color{112,139,102,255} : (z.type==1 ? Color{91,119,82,255} : Color{75,91,70,255});
            DrawCircleV(z.pos,z.radius+2,Color{22,24,22,255});
            DrawCircleV(z.pos,z.radius,body);
            DrawCircle(z.pos.x-5,z.pos.y-3,2,Color{210,45,38,255});
            DrawCircle(z.pos.x+5,z.pos.y-3,2,Color{210,45,38,255});
            const float bw=z.radius*2.5f;
            DrawText(TextFormat("%.0f",z.hp), (int)(z.pos.x-18), (int)(z.pos.y-z.radius-32),14,RAYWHITE);
            DrawBar(z.pos.x-bw/2,z.pos.y-z.radius-15,bw,7,z.hp/z.maxHp,RED,Color{65,30,30,255});
        }

        // Player body and weapon direction
        Vector2 mouse=GetMousePosition();
        Vector2 aim=Normalize(Sub(mouse,player));
        DrawCircleV(player,playerRadius+2,Color{10,12,13,255});
        DrawCircleV(player,playerRadius,Color{74,139,183,255});
        DrawCircleV(Add(player,Mul(aim,13)),5,Color{225,230,232,255});
        DrawLineEx(Add(player,Mul(aim,12)),Add(player,Mul(aim,27)),5,Color{190,195,198,255});

        // Small crosshair
        DrawLine((int)mouse.x-7,(int)mouse.y,(int)mouse.x-2,(int)mouse.y,RAYWHITE);
        DrawLine((int)mouse.x+2,(int)mouse.y,(int)mouse.x+7,(int)mouse.y,RAYWHITE);
        DrawLine((int)mouse.x,(int)mouse.y-7,(int)mouse.x,(int)mouse.y-2,RAYWHITE);
        DrawLine((int)mouse.x,(int)mouse.y+2,(int)mouse.x,(int)mouse.y+7,RAYWHITE);
        DrawCircleLines((int)mouse.x,(int)mouse.y,2,RAYWHITE);

        // Weapon/ammo panel
        DrawRectangle(sw-340,sh-95,320,75,Color{14,17,18,235});
        DrawText(gun.name,sw-322,sh-83,20,RAYWHITE);
        DrawText(TextFormat("%02d / %02d",gun.ammo,gun.magSize),sw-322,sh-55,23,Color{255,220,130,255});
        DrawText(TextFormat("RESERVE %d  |  SPARE MAGS %d",gun.reserve,gun.spareMagazines),sw-195,sh-53,12,Color{185,190,190,255});
        DrawText("1 GLOCK 17     2 AK-47     R RELOAD",sw-340,sh-112,13,Color{195,200,200,255});
        if (gun.reloading) DrawText("RELOADING...",sw-322,sh-28,12,Color{255,205,110,255});

        if (damageFlash>0) DrawRectangle(0,0,sw,sh,Color{180,20,20,(unsigned char)(damageFlash*65)});
        if (gameOver) {
            DrawRectangle(0,0,sw,sh,Color{0,0,0,180});
            const char* msg="YOU DIED";
            DrawText(msg,sw/2-130,sh/2-40,52,RED);
            DrawText("Close the window to exit",sw/2-112,sh/2+25,18,RAYWHITE);
        }
        EndDrawing();
    }
    CloseWindow();
    return 0;
}
