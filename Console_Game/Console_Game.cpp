// Console_Game.cpp : This file contains the 'main' function. Program execution begins and ends there.
//

#include <iostream>
#include <fcntl.h>
#include <io.h>
#include <windows.h>

/*
=====================================================================
TO DO
=====================================================================

> implement front and back frame buffer

> create another array for storing entity positions separate from world tiles
    have those entities interpreted and loaded into frame buffer afterwards

> make movement (and other stuff) work on ticks instead of just using sleep to make the framerate low

> set up player and entities in structs

> some kind of ui overlay

> git gud

*/



/*
=====================================================================
GLOBAL VAR
=====================================================================
*/


constexpr int WORLD_WIDTH = 100;
constexpr int WORLD_HEIGHT = 100;

constexpr int CONSOLE_WIDTH = 60;
constexpr int CONSOLE_HEIGHT = 40;

//GLobal game tick
int tick = 0;

//Seed for RNG state (XORshift PRNG)
unsigned int rngstate = 1337;

//Tile types
enum Tile {
    TILE_EMPTY,
    TILE_WALL,
    TILE_PLAYER,
};


//Array for storing the type of each world geometry "tile"
Tile worldtiles[WORLD_WIDTH * WORLD_HEIGHT];

//Make whole map visible for testing
bool SEE_ALL = false;

//Array for storying visible tiles
bool visible[WORLD_WIDTH * WORLD_HEIGHT];

//Array for storying explored tiles
bool explored[WORLD_WIDTH * WORLD_HEIGHT];

//Framebuffer structured as array
wchar_t framebuffer[CONSOLE_WIDTH * CONSOLE_HEIGHT];
//wchar_t backframebuffer[CONSOLE_WIDTH * CONSOLE_HEIGHT];

/*
=====================================================================
STRUCTS
=====================================================================
*/

struct Player {
    //int x, y;
    int points;
};

struct Entity
{
    int x, y;
    wchar_t glyph;
};

//instance of player
Player playerData;
//instance of player as entity
Entity player;


struct RoomNode {
    int x, y, w, h;
    bool solid;
};

struct Rectangle {
    int x, y, w, h;
    //bool fill;
};

/*
=====================================================================
FUNCTION DECLARATIONS
=====================================================================
*/

unsigned int rng();
void clearTiles();
void initializeTiles();
void update();
void clearVisibility();
void computeVisibility();
void buildFrameBuffer();
void renderFrameBuffer();
void input();
void initializePlayer();
void move(Entity& entity, int dx, int dy);
void movePlayer(int dx, int dy);
bool inBounds(int x, int y);
bool inCollision(Tile);
void generateRoom(RoomNode room);
void generateConn(int startx, int starty, int endx, int endy);
void generateRec(int x, int y, int w, int h);


/*
=====================================================================
MAIN
=====================================================================
*/

int main()
{
    _setmode(_fileno(stdout), _O_U16TEXT);

    //hide cursor
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);

    CONSOLE_CURSOR_INFO cursorInfo;

    GetConsoleCursorInfo(hOut, &cursorInfo);

    cursorInfo.bVisible = false;

    SetConsoleCursorInfo(hOut, &cursorInfo);

    //stuff starts happening here
    clearTiles();

    initializeTiles();

    initializePlayer();

    while (true) {

        //clearTiles();
        
        input();
        
        update();

        clearVisibility();

        computeVisibility();

        buildFrameBuffer();

        //Move curson back to start before rendering next frame
        COORD pos = { 0, 0 };
        SetConsoleCursorPosition(GetStdHandle(STD_OUTPUT_HANDLE), pos);

        renderFrameBuffer();

        Sleep(32);


    }
    
}

/*
=====================================================================
FUNCTION DEFINITIONS
=====================================================================
*/

unsigned int rng() {
    rngstate ^= rngstate << 11;
    rngstate ^= rngstate >> 17;
    rngstate ^= rngstate << 4;

    return rngstate;
}

void clearTiles() {
    for (int i = 0; i < WORLD_WIDTH * WORLD_HEIGHT; i++) {
        worldtiles[i] = TILE_WALL;
    }
    
}

void initializeTiles() {

    //generate world (badly)

    int spawnarea = 5;
    int centerx = WORLD_WIDTH / 2;
    int centery = WORLD_HEIGHT / 2;

    constexpr int roomcount = 20;
    int minroomsize = 6;
    int maxroomsize = 18;

    RoomNode spawn = { centerx, centery, spawnarea, spawnarea, false };

    RoomNode rooms[roomcount];

    //generated a room at the players starting location
    generateRoom(spawn);
    
    //generates random rooms at the RoomNodes
    for (int i = 0; i < roomcount; i++) {

        rooms[i].w = minroomsize + (rng() % (maxroomsize - minroomsize +1));
        rooms[i].h = minroomsize + (rng() % (maxroomsize - minroomsize + 1));
        rooms[i].x = (rooms[i].w / 2) + (rng() % (WORLD_WIDTH - rooms[i].w));
        rooms[i].y = (rooms[i].h / 2) + (rng() % (WORLD_HEIGHT - rooms[i].h));

        rooms[i].solid = false;

        generateRoom(rooms[i]);
    }

    //calls the connector generation function to link each room together
    for (int i = 1; i < roomcount; i++)
    {
        generateConn(
            rooms[i - 1].x,
            rooms[i - 1].y,
            rooms[i].x,
            rooms[i].y
        );
    }

}

void update() {
    


    tick++;
}

void clearVisibility()
{
    for (int i = 0; i < WORLD_WIDTH * WORLD_HEIGHT; i++)
    {
        visible[i] = false;
    }
}

void computeVisibility() {

    //temporary solution that created a box of visibility around player
    int visboxx = player.x - 5;
    int visboxy = player.y - 5;

    for (int y = visboxy; y < visboxy + 11; y++) {
        
        for (int x = visboxx; x < visboxx + 11; x++) {

            if (inBounds(x, y))
            {
                visible[y * WORLD_WIDTH + x] = true;
                explored[y * WORLD_WIDTH + x] = true;
            }

        }
    }


}

void buildFrameBuffer() {
    //Translate worldtiles to framebuffer

    /*
    █ Full block
    ▓ Dark shade
    ▒ Medium shade
    ░ Light shade
    ▀ Upper half
    ▄ Lower half
    ■ Square
    ● Circle
    */

    for (int y = 0; y < CONSOLE_HEIGHT; y++) {
         
        for (int x = 0; x < CONSOLE_WIDTH; x++) {

            int viewoffsetX = x + (player.x - (CONSOLE_WIDTH / 2));
            int viewoffsetY = y + (player.y - (CONSOLE_HEIGHT / 2));

            if (SEE_ALL == true) {
                switch (worldtiles[viewoffsetY * WORLD_WIDTH + viewoffsetX]) {

                case TILE_EMPTY:
                    framebuffer[y * CONSOLE_WIDTH + x] = L' ';
                    break;

                case TILE_WALL:
                    framebuffer[y * CONSOLE_WIDTH + x] = L'█';
                    break;

                default:
                    framebuffer[y * CONSOLE_WIDTH + x] = L' ';
                    break;

                }
            }

            else {
                switch (worldtiles[viewoffsetY * WORLD_WIDTH + viewoffsetX]) {

                case TILE_EMPTY:
                    if (!explored[viewoffsetY * WORLD_WIDTH + viewoffsetX]) {
                        framebuffer[y * CONSOLE_WIDTH + x] = L'█';
                    }
                    else if (!visible[viewoffsetY * WORLD_WIDTH + viewoffsetX]) {
                        framebuffer[y * CONSOLE_WIDTH + x] = L'░';
                    }
                    else {
                        framebuffer[y * CONSOLE_WIDTH + x] = L' ';
                    }
                    break;

                case TILE_WALL:
                    framebuffer[y * CONSOLE_WIDTH + x] = L'█';
                    break;

                default:
                    framebuffer[y * CONSOLE_WIDTH + x] = L'░';
                    break;

                }
            }


            //insert player glyph into framebuffer
            int playerIndex = (CONSOLE_WIDTH / 2) + ((CONSOLE_HEIGHT / 2) * CONSOLE_WIDTH);

            framebuffer[playerIndex] = player.glyph;


        }
        

    }
}

void renderFrameBuffer() {

    for (int y = 0; y < CONSOLE_HEIGHT; y++) {

        for (int x = 0; x < CONSOLE_WIDTH; x++) {

            std::wcout << framebuffer[y * CONSOLE_WIDTH + x];
        }

        std::wcout << L"\n";
    }
    
    //basic ui
    std::wcout
        << L"  X:"
        << player.x
        << L"  Y:"
        << player.y
        << L"  SCORE:"
        << playerData.points
        << L"        ";
}

void input() {
    
    if (GetAsyncKeyState('W') & 0x8000) {
        move(player, 0, -1);
    }

    if (GetAsyncKeyState('S') & 0x8000) {
        move(player, 0, +1);
    }

    if (GetAsyncKeyState('A') & 0x8000) {
        move(player, -1, 0);
    }

    if (GetAsyncKeyState('D') & 0x8000) {
        move(player, 1, 0);
    }
}

void initializePlayer() {

    int playerspawnY = WORLD_HEIGHT / 2;
    int playerspawnX = WORLD_WIDTH / 2;

    int startpoints = 0;

    player = { playerspawnX, playerspawnY };
    player.glyph = { L'☺' };
    playerData = { startpoints };


}

void move(Entity& entity, int dx, int dy) {

    int newX = entity.x + dx;
    int newY = entity.y + dy;

    //Block movement out of bounds
    if (!inBounds(newX, newY)) {
        return;
    }

    //Block movement to tile with collision
    Tile playerdestination = worldtiles[newY * WORLD_WIDTH + newX];

    if (inCollision(playerdestination)) {
        return;
    }

    //Update position if everything is like totally cool or whatever
    entity.x = newX;
    entity.y = newY;

}

bool inBounds(int x, int y) {
    
    if (x >= 0 && 
        x < WORLD_WIDTH && 
        y >= 0 && 
        y < WORLD_HEIGHT) {
        
        return true;

    }
    else {

        return false;
    }
}

bool inCollision(Tile checktile) {
    
    switch (checktile) {
    
    case TILE_WALL:
        return true;

    default:
        return false;
    }
}

void generateRoom(RoomNode room) {

    int offsetx = room.x - (room.w / 2);
    int offsety = room.y - (room.h / 2);

    for (int recy = offsety; recy < offsety + room.h; recy++) {

        for (int recx = offsetx; recx < offsetx + room.w; recx++) {
            if (room.solid == true) {
                worldtiles[recy * WORLD_WIDTH + recx] = TILE_WALL;
            }
            else {
                worldtiles[recy * WORLD_WIDTH + recx] = TILE_EMPTY;
            }
        }
    }
}

void generateConn(int x1, int y1, int x2, int y2) {
    
    int x = x1;
    int y = y1;

    // horizontal step
    while (x != x2)
    {
        worldtiles[y * WORLD_WIDTH + x] = TILE_EMPTY;

        if (x < x2)
            x++;
        else
            x--;
    }

    // vertical step
    while (y != y2)
    {
        worldtiles[y * WORLD_WIDTH + x] = TILE_EMPTY;

        if (y < y2)
            y++;
        else
            y--;
    }
}

void generateRec(int x, int y, int w, int h ) {

    for (int recy = y; recy <= h; recy++) {

        for (int recx = x; recx <= w; recx++) {
            
            framebuffer[recy * CONSOLE_WIDTH + recx] = L'■';

        }
    }
}