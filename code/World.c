// World.c

// *****INCLUDES*****
#include "World.h"
#include "raymath.h"

// DEBUG
#include "DebugLib.h"

// *****DEFINES*****

// *****TYPEDEFS*****

// *****PRIVATE VARIABLES*****

// *****PRIVATE FUNCTION PROTOTYPES*****
static void checkGroundCollisions(World* pWorld);

// *****PUBLIC FUNCTIONS*****
// UpdateWorld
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
    checkGroundCollisions(pWorld);

    // TODO need to find a good way to handle grapple collisions
    // TODO use conservation of momentum and collision direction to change velocities
    // TODO update positions so there is no overlap between players

    // TODO any player movements for ground collision reasons need to propogate out to
    // all players that are touching each other
}

// DrawWorld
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
// checkGroundCollisions
//  fills out the groundsTouchedArray for each player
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

            // use all of the colision information to move the player out of the colliding surfaces
            MovePlayerOutOfGround(p);

            // DEBUG
            gShowDebugFloat[2] = true;
            gShowDebugFloat[3] = true;
            gDebugFloat[2] = p->velocity.x;
            gDebugFloat[3] = p->velocity.y;
            gDebugEdges[0][0] = p->position;
            gDebugEdges[0][1] = Vector2Add(p->position, Vector2Scale(p->velocity, 10.0f));
            gShowDebugEdges[0] = true;
        }
    }
}

