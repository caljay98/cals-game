// World.c

// *****INCLUDES*****
#include "World.h"
#include "raymath.h"

// *****DEFINES*****
#define GROUND_CHECK_ITERS 4

// *****TYPEDEFS*****

// *****PRIVATE VARIABLES*****

// *****PRIVATE FUNCTION PROTOTYPES*****
static void checkGroundCollisions(World* pWorld);
static void checkPlayerCollision(World* pWorld);

// *****PUBLIC FUNCTIONS*****
void UpdateWorld(World* pWorld)
{
    // apply the inputs to the forces on each player
    for (int c = 0; c < MAX_PLAYERS; c++)
    {
        if (pWorld->playerActive[c])
        {
            CalcInputsAndWorldForces(&pWorld->playerArray[c]);
        }
    }

    // update projectiles, including if new projectiles are needed
    // TODO check if need projectiles are needed
    // TODO check for projectile collision, if so create an explosion or do damage

    // calculate the force and damage needed on players from explosions
    // TODO

    // update player velocities and positions using the forces
    for (int c = 0; c < MAX_PLAYERS; c++)
    {
        if (pWorld->playerActive[c])
        {
            // update velocity
            pWorld->playerArray[c].velocity.x += pWorld->playerArray[c].forces.x;
            pWorld->playerArray[c].velocity.y += pWorld->playerArray[c].forces.y;

            // if velocities are low enough, consider it zero speed
            ClampPlayerVelocity(&pWorld->playerArray[c]);

            // update position
            pWorld->playerArray[c].position.x += pWorld->playerArray[c].velocity.x;
            pWorld->playerArray[c].position.y += pWorld->playerArray[c].velocity.y;
        }
    }

    // check for player to ground collisions, including grapple collisions. Also update
    // player positions and remove velocity in any direction towards a ground
    for (int c = 0; c < GROUND_CHECK_ITERS; c++)
    {
        checkGroundCollisions(pWorld);
    }

    // handle collisions between players. Momentum will be conserved during
    // collisions and forces between the two will be averaged. If one of the
    // players is touching a wall, then the colision will be treated as touching
    // a wall, not a player
    checkPlayerCollision(pWorld);

    // TODO need to find a good way to handle grapple collisions
    // TODO use conservation of momentum and collision direction to change velocities
    // TODO update positions so there is no overlap between players
    // TODO any player movements for ground collision reasons need to propogate out to
    // all players that are touching each other
}

void DrawWorld(World* pWorld)
{
    int c = 0;
    for (c = 0; c < pWorld->numRectGrounds; c++)
    {
        DrawRectGround(&pWorld->rectGroundArray[c]);
    }

    for (c = 0; c < pWorld->numTriGrounds; c++)
    {
        DrawTriGround(&pWorld->triGroundArray[c]);
    }

    for (c = 0; c < MAX_PLAYERS; c++)
    {
        if (pWorld->playerActive[c] == true)
        {
            DrawPlayer(&pWorld->playerArray[c]);
        }
    }

    // TODO more when they are implemented
}

// *****PRIVATE FUNCTIONS*****

static void checkGroundCollisions(World* pWorld)
{
    for (int c = 0; c < MAX_PLAYERS; c++)
    {
        if (pWorld->playerActive[c] == true)
        {
            Player* p = &pWorld->playerArray[c];
            CollisionInfo colInfo;

            // reset the collision info for this player
            p->numGroundsTouched = 0;
            p->groundedNormal = (Vector2){ 0, 0 };

            // rectGround collisions
            for (int k = 0; k < pWorld->numRectGrounds; k++)
            {
                colInfo = TouchingRectGround(p, &pWorld->rectGroundArray[k]);
                if (colInfo.surfaceNormal.x != 0 || colInfo.surfaceNormal.y != 0) // direct comparison to 0 is ok here because no collision will be set to 0
                {
                    if (p->numGroundsTouched < MAX_GROUND_COLLISIONS)
                    {
                        p->groundsTouchedArray[p->numGroundsTouched] = colInfo;
                        p->numGroundsTouched++;
                        UpdatePlayerFromColInfo(p, &colInfo);
                    }
                }
            }

            // triGround collisions
            for (int k = 0; k < pWorld->numTriGrounds; k++)
            {
                colInfo = TouchingTriGround(p, &pWorld->triGroundArray[k]);
                if (colInfo.surfaceNormal.x != 0 || colInfo.surfaceNormal.y != 0) // direct comparison to 0 is ok here because no collision will be set to 0
                {
                    if (p->numGroundsTouched < MAX_GROUND_COLLISIONS)
                    {
                        p->groundsTouchedArray[p->numGroundsTouched] = colInfo;
                        p->numGroundsTouched++;
                        UpdatePlayerFromColInfo(p, &colInfo);
                    }
                }
            }

            // account for players that are touching multiple grounds. These
            // may need their velocity capped differently
            UpdatePlayerCornerTrap(p);

            // use all of the colision information to move the player out of the colliding surfaces
            MovePlayerOutOfGround(p);
        }
    }
}

static void checkPlayerCollision(World* pWorld)
{
    for (int c = 0; c < MAX_PLAYERS; c++)
    {
        if (pWorld->playerActive[c] == true)
        {
            Player* p1 = &pWorld->playerArray[c];

            for (int k = (c + 1); k < MAX_PLAYERS; k++)
            {
                if (pWorld->playerActive[k] == true)
                {
                    Player* p2 = &pWorld->playerArray[k];
                    CollisionInfo colInfo;

                    // check if the two players are colliding
                    colInfo = TouchingPlayer(p1, p2);
                    if (colInfo.surfaceNormal.x != 0 || colInfo.surfaceNormal.y != 0)
                    {
                        HandlePlayersColliding(p1, p2, &colInfo);
                    }
                }
            }
        }
    }
}

