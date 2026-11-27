// Player.h

#ifndef PLAYER_H
#define PLAYER_H

// *****INCLUDES*****
#include "raylib.h"
#include "RectGround.h"
#include "TriGround.h"
#include "CollisionLib.h"

// *****DEFINES*****
// TODO default mass, color?
#define MAX_GROUND_COLLISIONS (16) // some limit to the number of collisions to store
#define STANDABLE_GND_Y_THRESH   (-0.7f) // ~45deg

// *****TYPEDEFS*****
typedef struct Inputs
{
    bool leftInput;
    bool rightInput;
    bool jumpInput;
    bool shootInput;
} Inputs;

typedef struct Player
{
    Vector2 position; // position is the center of the player
    Vector2 velocity;
    Vector2 forces;
    float mass;

    // movement helpers
    int jumpFramesRemaining;
    
    // array for grounds that are being touched
    CollisionInfo groundsTouchedArray[MAX_GROUND_COLLISIONS];
    int numGroundsTouched;
    Vector2 groundedNormal; // normal for "feet touching ground" direction. (0, 0) is ungrounded
    Vector2 jumpNormal;

    // TODO other players that are colliding and the directions for ground propogation

    // TODO team, health, other game specific stuff

    Color color;
    Inputs inputs;
} Player;

// *****PUBLIC FUNCTION PROTOTYPES*****
void InitPlayer(Player* pPlayer);
CollisionInfo TouchingRectGround(Player* pPlayer, RectGround* pRectGround);
CollisionInfo TouchingTriGround(Player* pPlayer, TriGround* pTriGround);
CollisionInfo TouchingPlayer(Player* pPlayer1, Player* pPlayer2);
void CalcInputsAndWorldForces(Player* pPlayer);
void ClampPlayerVelocity(Player* pPlayer);
void UpdatePlayerFromColInfo(Player* pPlayer, CollisionInfo* colInfo);
void UpdatePlayerCornerTrap(Player* p);
void MovePlayerOutOfGround(Player* pPlayer);
void HandlePlayersColliding(Player* p1, Player* p2, CollisionInfo* colInfo);
void DrawPlayer(Player* player);

#endif
