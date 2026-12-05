#include "raylib.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace {
constexpr int W = 1280, H = 800;
constexpr float PI_ZERO = 3.14159265358979323846f;
constexpr float WORLD_W = 2600.0f, WORLD_H = 1900.0f;

float Clamp(float v, float a, float b) { return std::max(a, std::min(v, b)); }
float Len(Vector2 v) { return std::sqrt(v.x*v.x + v.y*v.y); }
Vector2 Add(Vector2 a, Vector2 b) { return {a.x+b.x,a.y+b.y}; }
Vector2 Sub(Vector2 a, Vector2 b) { return {a.x-b.x,a.y-b.y}; }
Vector2 Mul(Vector2 a,float s) { return {a.x*s,a.y*s}; }
Vector2 Norm(Vector2 v) { float l=Len(v); return l>0.001f?Mul(v,1.0f/l):Vector2{0,0}; }
float Dist(Vector2 a,Vector2 b) { return Len(Sub(a,b)); }
float Rand(float a,float b) { return a+(b-a)*(GetRandomValue(0,10000)/10000.0f); }
Color Alpha(Color c,unsigned char a) { c.a=a; return c; }

enum class Screen { Menu, Playing, Upgrade, Dead };
enum class GunId { Glock, AK };
struct Gun {
    const char* name;
    int magSize, damage, ammo, reserve;
    float delay, reloadTime, cooldown=0, reloadLeft=0;
    bool reloading=false;
};
struct Zombie {
    Vector2 p{}, knock{};
    float hp=100,maxHp=100,speed=60,damage=5,radius=18,attack=0,anim=0;
    int type=1;
    bool alive=true;
};
struct Bullet { Vector2 p{},v{}; float life=1; int damage=8; bool alive=true; };
struct Particle { Vector2 p{},v{}; float life=0.4f,maxLife=0.4f,size=3; Color color=WHITE; };
struct Obstacle { Rectangle r{}; int kind=0; };
struct Drop { Vector2 p{}; bool alive=true; };

Gun Glock() { return {"GLOCK 17",17,8,17,51,0.22f,1.15f}; }
Gun AK() { return {"AK-47",30,15,30,90,0.095f,1.65f}; }

Zombie MakeZombie(int t,Vector2 p,int wave) {
    Zombie z; z.p=p; z.type=t;
    if(t==0){z.hp=z.maxHp=80;z.speed=105;z.damage=3;z.radius=14;}
    else if(t==1){z.hp=z.maxHp=100;z.speed=65;z.damage=5;z.radius=18;}
    else {z.hp=z.maxHp=200;z.speed=38;z.damage=10;z.radius=25;}
    float scale=1.0f+std::min(wave-1,12)*0.07f;
    z.hp=z.maxHp*=scale; z.damage*=1.0f+std::min(wave-1,10)*0.04f;
    return z;
}
void Bar(float x,float y,float w,float h,float f,Color c) {
    DrawRectangle((int)x,(int)y,(int)w,(int)h,Color{20,19,18,220});
    DrawRectangle((int)x,(int)y,(int)(w*Clamp(f,0,1)),(int)h,c);
    DrawRectangleLines((int)x,(int)y,(int)w,(int)h,Color{5,6,6,255});
}
bool CircleRect(Vector2 p,float radius,Rectangle r) {
    float x=Clamp(p.x,r.x,r.x+r.width), y=Clamp(p.y,r.y,r.y+r.height);
    return Dist(p,{x,y})<radius;
}
void SpawnParticles(std::vector<Particle>& ps,Vector2 p,Color c,int count,float power) {
    for(int i=0;i<count;i++){float a=Rand(0,2*PI_ZERO),s=Rand(power*.25f,power);
        ps.push_back({p,{std::cos(a)*s,std::sin(a)*s},Rand(.18f,.5f),.5f,Rand(1.5f,4.0f),c});}
}
void DrawFloor(Vector2 center) {
    DrawRectangle(-200,-200,(int)WORLD_W+400,(int)WORLD_H+400,Color{47,52,48,255});
    int sx=(int)center.x/96*96-900, sy=(int)center.y/96*96-700;
    for(int y=sy;y<sy+1500;y+=96) for(int x=sx;x<sx+1800;x+=96) {
        DrawRectangle(x,y,94,94,((x/96+y/96)&1)?Color{49,55,50,255}:Color{53,58,52,255});
        DrawLine(x,y,x+94,y,Color{59,64,57,110});
        if(((x*13+y*7)%11)==0) DrawCircle(x+8+((x*17+y*3)&63),y+8+((x*5+y*19)&63),2,Color{78,72,61,100});
    }
}
void DrawObstacle(const Obstacle& o) {
    Rectangle r=o.r;
    DrawRectangle((int)r.x+8,(int)r.y+10,(int)r.width,(int)r.height,Color{18,20,19,100});
    if(o.kind==0) {
        DrawRectangleRec(r,Color{77,76,67,255});
        DrawRectangleLinesEx(r,4,Color{35,38,35,255});
        DrawRectangle((int)r.x+10,(int)r.y+10,(int)r.width-20,8,Color{119,112,94,255});
        for(int x=(int)r.x+20;x<r.x+r.width-10;x+=38) DrawLine(x,(int)r.y+18,x,(int)(r.y+r.height-12),Color{49,52,46,180});
    } else if(o.kind==1) {
        DrawRectangleRec(r,Color{80,87,82,255}); DrawRectangleLinesEx(r,3,Color{37,43,41,255});
        DrawRectangle((int)r.x+8,(int)r.y+8,(int)r.width-16,9,Color{128,132,119,255});
        DrawLine((int)r.x+10,(int)r.y+24,(int)(r.x+r.width-10),(int)(r.y+r.height-12),Color{49,56,52,255});
    } else {
        DrawRectangleRec(r,Color{105,83,60,255}); DrawRectangleLinesEx(r,3,Color{49,42,34,255});
        DrawLine((int)r.x+8,(int)r.y+8,(int)(r.x+r.width-8),(int)(r.y+r.height-8),Color{61,49,38,255});
        DrawLine((int)r.x+8,(int)(r.y+r.height-8),(int)(r.x+r.width-8),(int)r.y+8,Color{61,49,38,255});
    }
}
void DrawSurvivor(Texture2D sheet, Vector2 p, Vector2 aim, float anim,
                  bool moving, bool firing, bool reloading, bool crouching) {
    DrawEllipse((int)p.x,(int)(p.y+18),21,9,Color{12,14,13,125});
    const int columns=14, rows=7;
    const float cw=(float)sheet.width/columns, ch=(float)sheet.height/rows;
    int row = firing ? 3 : reloading ? 4 : crouching ? 4 : moving ? 1 : 0;
    int frames = row==0 ? 4 : 14;
    int frame = (int)(anim*(row==1?10.0f:row==3?15.0f:7.0f))%frames;
    Rectangle src{frame*cw,row*ch,cw,ch};
    if (aim.x < 0) { src.x += src.width; src.width = -src.width; }
    float scale = crouching ? 0.47f : 0.52f;
    Rectangle dst{p.x,p.y+3,cw*scale,ch*scale};
    DrawTexturePro(sheet,src,dst,{dst.width/2,dst.height/2},0,WHITE);
}
void DrawZombie(const Zombie& z) {
    float swing=std::sin(z.anim*8)*5;
    Color skin=z.type==0?Color{139,151,111,255}:z.type==1?Color{105,129,91,255}:Color{83,94,76,255};
    DrawEllipse((int)z.p.x,(int)(z.p.y+z.radius*.55f),(int)(z.radius*1.1f),(int)(z.radius*.48f),Color{15,17,15,105});
    Vector2 a={z.p.x- z.radius*.55f,z.p.y+swing*.35f};
    Vector2 b={z.p.x+ z.radius*.55f,z.p.y-swing*.35f};
    DrawLineEx(a,{a.x-5,a.y+z.radius*.9f},z.type==2?9:6,skin);
    DrawLineEx(b,{b.x+5,b.y+z.radius*.9f},z.type==2?9:6,skin);
    DrawCircleV(z.p,z.radius+2,Color{31,35,30,255});
    DrawCircleV(z.p,z.radius,skin);
    DrawCircleV({z.p.x- z.radius*.32f,z.p.y-z.radius*.12f},z.radius*.19f,Color{53,58,45,255});
    DrawCircleV({z.p.x+ z.radius*.32f,z.p.y-z.radius*.12f},z.radius*.19f,Color{53,58,45,255});
    DrawCircleV({z.p.x-z.radius*.3f,z.p.y-z.radius*.12f},2.4f,Color{204,48,38,255});
    DrawCircleV({z.p.x+z.radius*.3f,z.p.y-z.radius*.12f},2.4f,Color{204,48,38,255});
    DrawLineEx({z.p.x-z.radius*.35f,z.p.y+z.radius*.35f},{z.p.x+z.radius*.35f,z.p.y+z.radius*.35f},2,Color{42,36,32,255});
    DrawLineEx({z.p.x-z.radius*.6f,z.p.y},{z.p.x-z.radius*1.0f,z.p.y+z.radius*.5f+swing},z.type==2?8:5,skin);
    DrawLineEx({z.p.x+z.radius*.6f,z.p.y},{z.p.x+z.radius*1.0f,z.p.y+z.radius*.5f-swing},z.type==2?8:5,skin);
    float bw=z.radius*2.2f;
    Bar(z.p.x-bw/2,z.p.y-z.radius-13,bw,5,z.hp/z.maxHp,Color{190,48,39,255});
}
}

int main() {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(W,H,"ZERO // DEAD ZONE");
    SetTargetFPS(120); SetExitKey(KEY_NULL);
    Image shortImage=LoadImage("assets/photo_2026-12-06_01-16-29.jpg");
    Image longImage=LoadImage("assets/photo_2026-12-06_01-16-36.jpg");
    Texture2D playerSheets[2]{};
    if (shortImage.data) { ImageAlphaClear(&shortImage,Color{27,27,27,255},0.22f,0); playerSheets[0]=LoadTextureFromImage(shortImage); UnloadImage(shortImage); }
    if (longImage.data) { ImageAlphaClear(&longImage,Color{27,27,27,255},0.22f,0); playerSheets[1]=LoadTextureFromImage(longImage); UnloadImage(longImage); }
    int selectedCharacter=0;
    Screen screen=Screen::Menu;
    Camera2D camera{}; camera.offset={(float)GetScreenWidth()/2,(float)GetScreenHeight()/2}; camera.zoom=1.0f;
    Vector2 player{WORLD_W/2,WORLD_H/2};
    float hp=70,armor=45,playerSpeed=235,damageBonus=0,anim=0,flash=0,shake=0;
    int wave=1,kills=0,xp=0,level=1,nextXp=5,upgradeChoice=0;
    Gun guns[2]={Glock(),AK()}; int selected=0;
    std::vector<Zombie> zombies; std::vector<Bullet> bullets; std::vector<Particle> particles;
    std::vector<Obstacle> obstacles;
    std::vector<Drop> drops;
    for(int i=0;i<42;i++){
        float x=Rand(130,WORLD_W-250),y=Rand(130,WORLD_H-250);
        if(Dist({x,y},player)<260) continue;
        obstacles.push_back({{x,y,Rand(55,125),Rand(48,105)},GetRandomValue(0,2)});
    }
    auto spawnWave=[&](){
        int count=std::min(3+wave,18);
        for(int i=0;i<count;i++){
            int type=i%3; float a=Rand(0,2*PI_ZERO),r=Rand(530,720);
            Vector2 p={Clamp(player.x+std::cos(a)*r,40,WORLD_W-40),Clamp(player.y+std::sin(a)*r,40,WORLD_H-40)};
            zombies.push_back(MakeZombie(type,p,wave));
        }
    };
    auto reset=[&](){
        player={WORLD_W/2,WORLD_H/2}; hp=70;armor=45;wave=1;kills=0;xp=0;level=1;nextXp=5;
        guns[0]=Glock();guns[1]=AK();selected=0;zombies.clear();bullets.clear();particles.clear();drops.clear();
        spawnWave();screen=Screen::Playing;
    };
    bool muzzle=false;
    while(!WindowShouldClose()){
        float dt=std::min(GetFrameTime(),.04f); int sw=GetScreenWidth(),sh=GetScreenHeight();
        camera.offset={(float)sw/2,(float)sh/2};
        Gun& gun=guns[selected]; gun.cooldown=std::max(0.0f,gun.cooldown-dt);
        anim+=dt;flash=std::max(0.0f,flash-dt*2.5f);shake=std::max(0.0f,shake-dt*24);
        if(screen==Screen::Menu){
            if(IsKeyPressed(KEY_ENTER)||IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) reset();
        } else if(screen==Screen::Dead){
            if(IsKeyPressed(KEY_ENTER)) reset();
            if(IsKeyPressed(KEY_ESCAPE)) screen=Screen::Menu;
        } else if(screen==Screen::Upgrade){
            if(IsKeyPressed(KEY_ONE)||IsKeyPressed(KEY_KP_1)) upgradeChoice=1;
            if(IsKeyPressed(KEY_TWO)||IsKeyPressed(KEY_KP_2)) upgradeChoice=2;
            if(IsKeyPressed(KEY_THREE)||IsKeyPressed(KEY_KP_3)) upgradeChoice=3;
            if(upgradeChoice){
                if(upgradeChoice==1) damageBonus+=3;
                if(upgradeChoice==2) playerSpeed+=22;
                if(upgradeChoice==3){hp=std::min(100.0f,hp+25);armor=std::min(100.0f,armor+15);}
                upgradeChoice=0;screen=Screen::Playing;
            }
        } else {
            if(IsKeyPressed(KEY_ESCAPE)) screen=Screen::Menu;
            if(IsKeyPressed(KEY_C)) selectedCharacter=1-selectedCharacter;
            if(IsKeyPressed(KEY_ONE)) selected=0;
            if(IsKeyPressed(KEY_TWO)) selected=1;
            Gun& active=guns[selected];
            Vector2 aim=Norm(Sub(GetScreenToWorld2D(GetMousePosition(),camera),player));
            Vector2 move{(float)(IsKeyDown(KEY_D)-IsKeyDown(KEY_A)),(float)(IsKeyDown(KEY_S)-IsKeyDown(KEY_W))};
            move=Norm(move);
            Vector2 next=Add(player,Mul(move,playerSpeed*dt));
            bool blocked=false;
            for(const auto& o:obstacles) if(CircleRect(next,15,o.r)){blocked=true;break;}
            if(!blocked) player=next;
            player.x=Clamp(player.x,24,WORLD_W-24);player.y=Clamp(player.y,24,WORLD_H-24);
            bool moving=Len(move)>.1f;
            if(IsKeyPressed(KEY_R)&&!active.reloading&&active.ammo<active.magSize&&active.reserve>0){
                active.reloading=true;active.reloadLeft=active.reloadTime;
            }
            if(active.reloading){active.reloadLeft-=dt;if(active.reloadLeft<=0){
                int n=std::min(active.magSize-active.ammo,active.reserve);active.ammo+=n;active.reserve-=n;active.reloading=false;}}
            muzzle=false;
            if(IsMouseButtonDown(MOUSE_BUTTON_LEFT)&&!active.reloading&&active.cooldown<=0&&active.ammo>0){
                float spread=selected==0?.025f:.055f;float a=std::atan2(aim.y,aim.x)+Rand(-spread,spread);
                Vector2 dir={std::cos(a),std::sin(a)};
                bullets.push_back({Add(player,Mul(dir,32)),Mul(dir,selected==0?900:1050),1.0f,active.damage+(int)damageBonus,true});
                active.ammo--;active.cooldown=active.delay;muzzle=true;
                SpawnParticles(particles,Add(player,Mul(dir,35)),Color{255,192,105,255},4,100);
                if(selected==1) shake=2.2f;
            }
            for(auto& b:bullets) if(b.alive){
                b.p=Add(b.p,Mul(b.v,dt));b.life-=dt;
                if(b.life<=0||b.p.x<0||b.p.y<0||b.p.x>WORLD_W||b.p.y>WORLD_H)b.alive=false;
                for(auto& z:zombies) if(b.alive&&z.alive&&Dist(b.p,z.p)<z.radius+4){
                    z.hp-=b.damage;z.knock=Mul(Norm(b.v),100);b.alive=false;
                    SpawnParticles(particles,b.p,Color{139,42,35,255},7,95);
                    if(z.hp<=0){z.alive=false;kills++;xp++;SpawnParticles(particles,z.p,Color{112,38,33,255},15,125);
                        if(GetRandomValue(0,100)<14)drops.push_back({z.p,true});}
                }
            }
            for(auto& z:zombies)if(z.alive){
                z.anim+=dt;z.attack=std::max(0.0f,z.attack-dt);
                z.p=Add(z.p,Mul(z.knock,dt));z.knock=Mul(z.knock,std::max(0.0f,1-dt*7));
                Vector2 d=Norm(Sub(player,z.p));Vector2 n=Add(z.p,Mul(d,z.speed*dt));
                bool hit=false;for(const auto&o:obstacles)if(CircleRect(n,z.radius,o.r)){hit=true;break;}
                if(!hit)z.p=n;
                if(Dist(player,z.p)<z.radius+17&&z.attack<=0){
                    float hitDmg=z.damage;float absorb=std::min(armor,hitDmg);armor-=absorb;hp=std::max(0.0f,hp-(hitDmg-absorb));
                    z.attack=.9f;flash=.65f;shake=4;if(hp<=0)screen=Screen::Dead;
                }
            }
            for(auto& d:drops)if(d.alive&&Dist(player,d.p)<34){d.alive=false;hp=std::min(100.0f,hp+12);armor=std::min(100.0f,armor+8);}
            for(auto& p:particles)if(p.life>0){p.p=Add(p.p,Mul(p.v,dt));p.v=Mul(p.v,std::max(0.0f,1-dt*3));p.life-=dt;}
            bullets.erase(std::remove_if(bullets.begin(),bullets.end(),[](auto&v){return !v.alive;}),bullets.end());
            zombies.erase(std::remove_if(zombies.begin(),zombies.end(),[](auto&v){return !v.alive;}),zombies.end());
            particles.erase(std::remove_if(particles.begin(),particles.end(),[](auto&v){return v.life<=0;}),particles.end());
            if(xp>=nextXp){level++;nextXp+=5+level*2;screen=Screen::Upgrade;}
            if(zombies.empty()&&screen==Screen::Playing){wave++;for(auto&g:guns){g.ammo=g.magSize;g.reserve=std::min(g.reserve+g.magSize/2,240);}spawnWave();}
        }
        camera.target=player;
        if(shake>0){camera.offset.x+=Rand(-shake,shake);camera.offset.y+=Rand(-shake,shake);}
        BeginDrawing();ClearBackground(Color{17,20,19,255});
        BeginMode2D(camera);
        DrawFloor(player);
        for(const auto&o:obstacles)DrawObstacle(o);
        for(const auto&d:drops)if(d.alive){DrawCircleV(d.p,11,Color{31,28,20,255});DrawCircleV(d.p,7,Color{226,190,76,255});DrawCircleLines((int)d.p.x,(int)d.p.y,12,Color{255,228,129,255});}
        for(const auto&b:bullets){DrawLineEx(b.p,Sub(b.p,Mul(Norm(b.v),17)),3,Color{255,220,145,220});}
        for(const auto&z:zombies)DrawZombie(z);
        Vector2 worldMouse=GetScreenToWorld2D(GetMousePosition(),camera);
        bool playerMoving=screen==Screen::Playing&&(IsKeyDown(KEY_W)||IsKeyDown(KEY_A)||IsKeyDown(KEY_S)||IsKeyDown(KEY_D));
        bool playerCrouching=screen==Screen::Playing&&IsKeyDown(KEY_LEFT_CONTROL);
        if(playerSheets[selectedCharacter].id!=0)
            DrawSurvivor(playerSheets[selectedCharacter],player,Norm(Sub(worldMouse,player)),anim,
                         playerMoving,muzzle,gun.reloading,playerCrouching);
        else
            DrawCircleV(player,15,Color{82,112,122,255});
        for(const auto&p:particles){unsigned char a=(unsigned char)(255*Clamp(p.life/p.maxLife,0,1));DrawCircleV(p.p,p.size,p.color.a==255?Alpha(p.color,a):p.color);}
        EndMode2D();
        DrawRectangle(0,0,sw,72,Color{12,15,16,245});
        DrawText("ZERO  /  DEAD ZONE",22,19,24,Color{220,225,215,255});
        DrawText(TextFormat("DAY %02d",wave),sw/2-50,26,18,Color{202,186,145,255});
        DrawText(TextFormat("LVL %d   XP %d/%d   KILLS %d",level,xp,nextXp,kills),sw-310,26,16,Color{195,204,192,255});
        DrawText("HEALTH",22,91,13,RAYWHITE);Bar(90,91,205,16,hp/100,Color{190,51,43,255});
        DrawText(TextFormat("%02.0f",hp),304,91,14,RAYWHITE);
        DrawText("ARMOR",22,116,13,Color{180,190,198,255});Bar(90,116,205,12,armor/100,Color{148,164,177,255});
        DrawRectangle(sw-340,sh-102,320,82,Color{12,15,16,235});
        DrawText(gun.name,sw-322,sh-91,19,RAYWHITE);
        DrawText(TextFormat("%02d / %02d",gun.ammo,gun.magSize),sw-322,sh-62,24,Color{242,208,139,255});
        DrawText(TextFormat("RESERVE %d",gun.reserve),sw-174,sh-58,14,Color{190,198,190,255});
        DrawText("1 GLOCK     2 AK     R RELOAD",sw-340,sh-122,13,Color{185,193,184,255});
        if(gun.reloading)DrawText("RELOADING",sw-322,sh-32,12,Color{255,208,126,255});
        DrawText("WASD MOVE  /  MOUSE AIM  /  LMB FIRE",22,sh-30,13,Color{177,187,177,255});
        if(flash>0)DrawRectangle(0,0,sw,sh,Alpha(Color{180,20,15,255},(unsigned char)(flash*70)));
        if(screen==Screen::Menu){
            DrawRectangle(0,0,sw,sh,Color{5,8,9,210});
            DrawText("ZERO",sw/2-150,sh/2-160,76,Color{210,220,208,255});
            DrawText("DEAD ZONE",sw/2-150,sh/2-82,34,Color{173,64,51,255});
            DrawText("A ZOMBIE SURVIVAL ROGUELITE",sw/2-160,sh/2-20,18,Color{183,190,178,255});
            DrawText("PRESS ENTER TO SURVIVE",sw/2-155,sh/2+72,20,Color{237,205,139,255});
            DrawText("WASD  MOVE     MOUSE  AIM     LMB  FIRE",sw/2-190,sh/2+120,15,Color{155,166,157,255});
        }
        if(screen==Screen::Upgrade){
            DrawRectangle(0,0,sw,sh,Color{5,8,9,220});
            DrawText("FIELD UPGRADE",sw/2-170,sh/2-160,38,Color{229,218,191,255});
            DrawText("CHOOSE ONE IMPROVEMENT",sw/2-145,sh/2-105,17,Color{170,180,171,255});
            DrawText("1  /  HEAVY CALIBER   +3 WEAPON DAMAGE",sw/2-235,sh/2-40,19,RAYWHITE);
            DrawText("2  /  LIGHT FOOTED    +22 MOVE SPEED",sw/2-235,sh/2+12,19,RAYWHITE);
            DrawText("3  /  MEDICAL SUPPLY  +25 HP / +15 ARMOR",sw/2-235,sh/2+64,19,RAYWHITE);
        }
        if(screen==Screen::Dead){
            DrawRectangle(0,0,sw,sh,Color{5,6,7,220});
            DrawText("YOU DIED",sw/2-145,sh/2-70,54,Color{190,55,47,255});
            DrawText(TextFormat("SURVIVED UNTIL DAY %d   /   KILLS %d",wave,kills),sw/2-190,sh/2+5,18,RAYWHITE);
            DrawText("ENTER  RETRY       ESC  MENU",sw/2-165,sh/2+65,17,Color{220,202,161,255});
        }
        EndDrawing();
    }
    if(playerSheets[0].id) UnloadTexture(playerSheets[0]);
    if(playerSheets[1].id) UnloadTexture(playerSheets[1]);
    CloseWindow();return 0;
}
