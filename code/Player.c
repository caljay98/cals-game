// Player.c

// *****INCLUDES*****
#include "Player.h"
#include "raymath.h"
#include <float.h>
#include <stdlib.h>

// *****DEFINES*****
// shape defines
#define NUM_RECT_VERTECIES              (4)
#define MAX_POLYGON_VERTECIES           (4) // increase this if we need to support more complex polygons
#define PLAYER_WIDTH                    (40.0f)
#define PLAYER_HEIGHT                   (90.0f)
#define PLAYER_ROUNDED_RADIUS           (20.0f) // must be <= 0.5*PLAYER_WIDTH

// vector drawing defines
#define COLLISION_INFO_COLOR            (ORANGE)
#define GROUNDED_NORMAL_COLOR           (GREEN)
#define COLLISION_INFO_LEN              (15.0f)
#define COLLISION_INFO_THICKNESS        (4.0f)
#define COLLISION_INFO_RADIUS           (5.0f)

// movement defines
#define PLAYER_ACCEL_GROUND             (1.0f) // ground acceleration per frame
#define PLAYER_ACCEL_AIR                (1.0f) // air acceleration per frame
#define PLAYER_FRICTION_GROUND          (0.1f)
#define PLAYER_FRICTION_AIR             (0.2f)
#define PLAYER_JUMP_FORCE               (-20.0f) // initial jump impulse speed
#define PLAYER_JUMP_HOLD_FORCE          (-5.0f) // extra force applied each jump-hold frame
#define PLAYER_MIN_VELOCITY             (0.1f) // if velocity goes below this value in both x and y, stop the player
#define PLAYER_NO_FORCES_THRESH         (0.5f) // used for the noforces speed min
#define PLAYER_MIN_VELOCITY_NOFORCES    (1.0f) // a higher value to stop movement for if there are no forces acting on the player
#define PLAYER_MAX_HOLD_FRAMES          (5) // number of frames jump can be held
#define GRAVITY_Y                       (1.5f) // downward acceleration (positive Y)
#define GROUNDED_GRAVITY_Y              (0.2f) // gravity while grounded to keep the player grounded
// TODO may want to add some max speed defines

// player physics defines
#define PLAYER_DEFAULT_MASS             (1.0f)
#define PLAYER_POSITION_ADJ_PREPORTION  (0.9f) // when moving the player, preportion of the collision depth to move the player back
#define PLAYER_COLLISION_ELASTICITY     (0.8f) // [0-1], amount of energy conserved

// *****TYPEDEFS*****

// *****PRIVATE VARIABLES*****

// *****PRIVATE FUNCTION PROTOTYPES*****
static Vector2 findColPointPlayerTriGround(CollisionInfo* pColInfo, Player* pPlayer, TriGround* pTriGound);
static Vector2 calcGroundTangent(Vector2 normal);
static float slopeSpeedScale(Vector2 normal);
static Vector2 groundFrictionForce(Player* p, Vector2 tangent);
static Vector2 airFrictionForce(Player* p);

// *****PUBLIC FUNCTIONS*****
void InitPlayer(Player* pPlayer)
{
    pPlayer->mass = PLAYER_DEFAULT_MASS;
    // TODO more defaults
}

CollisionInfo TouchingRectGround(Player* pPlayer, RectGround* pRectGround)
{
    CollisionInfo retVal = { 0 };
    float playerLeft = pPlayer->position.x - (PLAYER_WIDTH / 2.0f);
    float playerRight = pPlayer->position.x + (PLAYER_WIDTH / 2.0f);
    float playerTop = pPlayer->position.y - (PLAYER_HEIGHT / 2.0f);
    float playerBot = pPlayer->position.y + (PLAYER_HEIGHT / 2.0f);
    float rectLeft = pRectGround->position.x;
    float rectRight = pRectGround->position.x + pRectGround->width;
    float rectTop = pRectGround->position.y;
    float rectBot = pRectGround->position.y + pRectGround->height;

    // check if the bounding box of the player is within the rect box. If no there
    // must not be a collision
    if (playerRight >= rectLeft && playerLeft <= rectRight &&
        playerTop <= rectBot && playerBot >= rectTop)
    {
        // find the offsets from each edge of the player
        float leftOffset = playerLeft - rectRight;
        float rightOffset = rectLeft - playerRight;
        float topOffset = playerTop - rectBot;
        float botOffset = rectTop - playerBot;

        int offsetsLessThanRadius = 0;
        if (leftOffset > -PLAYER_ROUNDED_RADIUS) offsetsLessThanRadius++;
        if (rightOffset > -PLAYER_ROUNDED_RADIUS) offsetsLessThanRadius++;
        if (topOffset > -PLAYER_ROUNDED_RADIUS) offsetsLessThanRadius++;
        if (botOffset > -PLAYER_ROUNDED_RADIUS) offsetsLessThanRadius++;

        // check if 3 of 4 offsets are more than the corner radii. If so raw rectangular
        // collision can be used. Collision directions will be the 4 cardinal directions
        // and the position will be in line with the player center of mass
        if (offsetsLessThanRadius <= 1)
        {
            // this if order prioritizes touching the order: bottom, left, right, top
            if (botOffset >= leftOffset && botOffset >= rightOffset && botOffset >= topOffset)
            {
                // ground is on the bottom
                retVal.surfaceNormal.x = 0.0f;
                retVal.surfaceNormal.y = -1.0f;
                retVal.colPosition.x = pPlayer->position.x;
                retVal.colPosition.y = rectTop;
                retVal.colDepth = botOffset;
            }
            else if (leftOffset >= rightOffset && leftOffset >= topOffset && leftOffset >= botOffset)
            {
                // ground is on the left
                retVal.surfaceNormal.x = 1.0f;
                retVal.surfaceNormal.y = 0.0f;
                retVal.colPosition.x = rectRight;
                retVal.colPosition.y = pPlayer->position.y;
                retVal.colDepth = leftOffset;
            }
            else if (rightOffset >= leftOffset && rightOffset >= topOffset && rightOffset >= botOffset)
            {
                // ground is on the right
                retVal.surfaceNormal.x = -1.0f;
                retVal.surfaceNormal.y = 0.0f;
                retVal.colPosition.x = rectLeft;
                retVal.colPosition.y = pPlayer->position.y;
                retVal.colDepth = rightOffset;
            }
            else
            {
                // ground is on the top
                retVal.surfaceNormal.x = 0.0f;
                retVal.surfaceNormal.y = 1.0f;
                retVal.colPosition.x = pPlayer->position.x;
                retVal.colPosition.y = rectBot;
                retVal.colDepth = topOffset;
            }
        }
        else
        {
            // we must be touching on a corner. Figure out which corner and calculate based on
            // that one. NOTE: there may be no collision if the corner of the rect is outside the
            // corner radius of the player
            Vector2 circleCenter;
            Vector2 rectCorner;
            Vector2 playerCenter = pPlayer->position;
            Vector2 rectCenter = pRectGround->position;
            rectCenter.x += (pRectGround->width / 2.0f);
            rectCenter.y += (pRectGround->height / 2.0f);

            if (playerCenter.x <= rectCenter.x && playerCenter.y <= rectCenter.y)
            {
                // ground is on the bottom right
                circleCenter.x = (playerCenter.x + PLAYER_WIDTH / 2.0) - PLAYER_ROUNDED_RADIUS;
                circleCenter.y = (playerCenter.y + PLAYER_HEIGHT / 2.0) - PLAYER_ROUNDED_RADIUS;
                rectCorner.x = rectLeft;
                rectCorner.y = rectTop;
            }
            else if (playerCenter.x >= rectCenter.x && playerCenter.y <= rectCenter.y)
            {
                // ground is on the bottom left
                circleCenter.x = (playerCenter.x - PLAYER_WIDTH / 2.0) + PLAYER_ROUNDED_RADIUS;
                circleCenter.y = (playerCenter.y + PLAYER_HEIGHT / 2.0) - PLAYER_ROUNDED_RADIUS;
                rectCorner.x = rectRight;
                rectCorner.y = rectTop;
            }
            else if (playerCenter.x >= rectCenter.x && playerCenter.y >= rectCenter.y)
            {
                // ground is on the top left
                circleCenter.x = (playerCenter.x - PLAYER_WIDTH / 2.0) + PLAYER_ROUNDED_RADIUS;
                circleCenter.y = (playerCenter.y - PLAYER_HEIGHT / 2.0) + PLAYER_ROUNDED_RADIUS;
                rectCorner.x = rectRight;
                rectCorner.y = rectBot;
            }
            else
            {
                // ground is on the top right
                circleCenter.x = (playerCenter.x + PLAYER_WIDTH / 2.0) - PLAYER_ROUNDED_RADIUS;
                circleCenter.y = (playerCenter.y - PLAYER_HEIGHT / 2.0) + PLAYER_ROUNDED_RADIUS;
                rectCorner.x = rectLeft;
                rectCorner.y = rectBot;
            }

            // check if the corner distance is less than the radius
            float circleOffset = Vector2Distance(rectCorner, circleCenter);
            if (circleOffset <= PLAYER_ROUNDED_RADIUS)
            {
                // there is a collision to the corner of the rectangle
                retVal.colPosition = rectCorner;

                // calculate the surface normal by finding two points on the rectangle that
                // collide with the circle. The surfance normal will be perpendicualr to that
                Vector2 rectCornerNorm = Vector2Subtract(rectCorner, circleCenter);
                Vector2 point1;
                Vector2 point2;
                Vector2 surfVector;

                // calculate the circle x of the corner y
                point1.y = rectCornerNorm.y;
                point1.x = sqrtf((PLAYER_ROUNDED_RADIUS * PLAYER_ROUNDED_RADIUS) -
                    (point1.y * point1.y));
                if (rectCornerNorm.x < 0) point1.x = -point1.x;

                // calculate the circle y of the corner x
                point2.x = rectCornerNorm.x;
                point2.y = sqrtf((PLAYER_ROUNDED_RADIUS * PLAYER_ROUNDED_RADIUS) -
                    (point2.x * point2.x));
                if (rectCornerNorm.y < 0) point2.y = -point2.y;

                // calculate the normal from the two points generated
                surfVector = Vector2Normalize(Vector2Subtract(point1, point2));
                if (Vector2Equals(surfVector, Vector2Zero()))
                {
                    // the two points must have been equal. Just return the vector of the
                    // rect corner to the circle center instead of the surface normal
                    retVal.surfaceNormal = Vector2Normalize(Vector2Negate(rectCornerNorm));
                }
                else
                {
                    if ((rectCornerNorm.x < 0 && rectCornerNorm.y < 0) ||
                        (rectCornerNorm.x > 0 && rectCornerNorm.y > 0))
                    {
                        retVal.surfaceNormal.x = surfVector.y;
                        retVal.surfaceNormal.y = -surfVector.x;
                    }
                    else
                    {
                        retVal.surfaceNormal.x = -surfVector.y;
                        retVal.surfaceNormal.y = surfVector.x;
                    }
                }

                // remember to set the collision depth
                retVal.colDepth = circleOffset - PLAYER_ROUNDED_RADIUS;
            }
            // else no collision
        }
    }
    // else no collision, leave the retVal zeroed out
    return retVal;
}

CollisionInfo TouchingTriGround(Player* pPlayer, TriGround* pTriGround)
{
    CollisionInfo retVal = { 0 }; // retVal will store the max depth
    retVal.colDepth = FLT_MAX;
    CollisionInfo outerBoxColInfo;
    CollisionInfo tempColInfo;
    Vector2 cornerCirclePos;
    bool centerRectTouching = false;

    // use SAT to see if the rectangle bounding box of the player and the triangle are
    // colliding. Get information about what rect/tri edges are colliding
    Vector2 rectVertArray[NUM_RECT_VERTECIES];
    rectVertArray[0].x = pPlayer->position.x - (PLAYER_WIDTH / 2.0f); // top left
    rectVertArray[0].y = pPlayer->position.y - (PLAYER_HEIGHT / 2.0f);
    rectVertArray[1].x = pPlayer->position.x + (PLAYER_WIDTH / 2.0f); // top right
    rectVertArray[1].y = pPlayer->position.y - (PLAYER_HEIGHT / 2.0f);
    rectVertArray[2].x = pPlayer->position.x + (PLAYER_WIDTH / 2.0f); // bottom right
    rectVertArray[2].y = pPlayer->position.y + (PLAYER_HEIGHT / 2.0f);
    rectVertArray[3].x = pPlayer->position.x - (PLAYER_WIDTH / 2.0f); // bottom left
    rectVertArray[3].y = pPlayer->position.y + (PLAYER_HEIGHT / 2.0f);

    // call the function. Shape1 is the player and shape2 is the ground
    outerBoxColInfo = SatCollisionPolyPoly(rectVertArray, NUM_RECT_VERTECIES,
        pTriGround->verteces, NUM_TRI_VERTECES, NULL);


    // if the outer box is colliding, a more detailed analysis is needed
    if (outerBoxColInfo.surfaceNormal.x != 0 || outerBoxColInfo.surfaceNormal.y != 0)
    {
        // break the rounded rectangle into 6 shapes (maybe less depending on corner
        // radius). Check each shape using SAT and find the maximum depth where the
        // shapes are still touching. This will be the normal and depth we will use.
        // This may deturmine the player and triangle are not touching

        // wide box
        if (SideRectOnly(outerBoxColInfo.surfaceNormal))
        {
            rectVertArray[0].x = pPlayer->position.x - (PLAYER_WIDTH / 2.0f); // top left
            rectVertArray[0].y = pPlayer->position.y - (PLAYER_HEIGHT / 2.0f) + PLAYER_ROUNDED_RADIUS;
            rectVertArray[1].x = pPlayer->position.x + (PLAYER_WIDTH / 2.0f); // top right
            rectVertArray[1].y = pPlayer->position.y - (PLAYER_HEIGHT / 2.0f) + PLAYER_ROUNDED_RADIUS;
            rectVertArray[2].x = pPlayer->position.x + (PLAYER_WIDTH / 2.0f); // bottom right
            rectVertArray[2].y = pPlayer->position.y + (PLAYER_HEIGHT / 2.0f) - PLAYER_ROUNDED_RADIUS;
            rectVertArray[3].x = pPlayer->position.x - (PLAYER_WIDTH / 2.0f); // bottom left
            rectVertArray[3].y = pPlayer->position.y + (PLAYER_HEIGHT / 2.0f) - PLAYER_ROUNDED_RADIUS;
            tempColInfo = SatCollisionPolyPoly(rectVertArray, NUM_RECT_VERTECIES,
                pTriGround->verteces, NUM_TRI_VERTECES, &SideRectOnly);
            if ((tempColInfo.surfaceNormal.x != 0 || tempColInfo.surfaceNormal.y != 0) &&
                tempColInfo.colDepth < retVal.colDepth)
            {
                retVal = tempColInfo;
                centerRectTouching = true;
            }
        }

        // tall box
        if (TopBotRectOnly(outerBoxColInfo.surfaceNormal))
        {
            rectVertArray[0].x = pPlayer->position.x - (PLAYER_WIDTH / 2.0f) + PLAYER_ROUNDED_RADIUS; // top left
            rectVertArray[0].y = pPlayer->position.y - (PLAYER_HEIGHT / 2.0f);
            rectVertArray[1].x = pPlayer->position.x + (PLAYER_WIDTH / 2.0f) - PLAYER_ROUNDED_RADIUS; // top right
            rectVertArray[1].y = pPlayer->position.y - (PLAYER_HEIGHT / 2.0f);
            rectVertArray[2].x = pPlayer->position.x + (PLAYER_WIDTH / 2.0f) - PLAYER_ROUNDED_RADIUS; // bottom right
            rectVertArray[2].y = pPlayer->position.y + (PLAYER_HEIGHT / 2.0f);
            rectVertArray[3].x = pPlayer->position.x - (PLAYER_WIDTH / 2.0f) + PLAYER_ROUNDED_RADIUS; // bottom left
            rectVertArray[3].y = pPlayer->position.y + (PLAYER_HEIGHT / 2.0f);
            tempColInfo = SatCollisionPolyPoly(rectVertArray, NUM_RECT_VERTECIES,
                pTriGround->verteces, NUM_TRI_VERTECES, &TopBotRectOnly);
            if ((tempColInfo.surfaceNormal.x != 0 || tempColInfo.surfaceNormal.y != 0) &&
                tempColInfo.colDepth < retVal.colDepth)
            {
                retVal = tempColInfo;
                centerRectTouching = true;
            }
        }

        // top left corner circle
        if ((centerRectTouching && DownRightOnlyExclusive(outerBoxColInfo.surfaceNormal)) ||
            (!centerRectTouching && DownRightOnlyInclusive(outerBoxColInfo.surfaceNormal)))
        {
            cornerCirclePos.x = pPlayer->position.x - (PLAYER_WIDTH / 2.0f) + PLAYER_ROUNDED_RADIUS;
            cornerCirclePos.y = pPlayer->position.y - (PLAYER_HEIGHT / 2.0f) + PLAYER_ROUNDED_RADIUS;
            tempColInfo = SatCollisionCirclePoly(cornerCirclePos, PLAYER_ROUNDED_RADIUS,
                pTriGround->verteces, NUM_TRI_VERTECES, &DownRightOnlyInclusive);
            if ((tempColInfo.surfaceNormal.x != 0 || tempColInfo.surfaceNormal.y != 0) &&
                tempColInfo.colDepth < retVal.colDepth)
            {
                retVal = tempColInfo;
            }
        }

        // top right corner circle
        if ((centerRectTouching && DownLeftOnlyExclusive(outerBoxColInfo.surfaceNormal)) ||
            (!centerRectTouching && DownLeftOnlyInclusive(outerBoxColInfo.surfaceNormal)))
        {
            cornerCirclePos.x = pPlayer->position.x + (PLAYER_WIDTH / 2.0f) - PLAYER_ROUNDED_RADIUS;
            cornerCirclePos.y = pPlayer->position.y - (PLAYER_HEIGHT / 2.0f) + PLAYER_ROUNDED_RADIUS;
            tempColInfo = SatCollisionCirclePoly(cornerCirclePos, PLAYER_ROUNDED_RADIUS,
                pTriGround->verteces, NUM_TRI_VERTECES, &DownLeftOnlyInclusive);
            if ((tempColInfo.surfaceNormal.x != 0 || tempColInfo.surfaceNormal.y != 0) &&
                tempColInfo.colDepth < retVal.colDepth)
            {
                retVal = tempColInfo;
            }
        }

        // bottom right corner circle
        if ((centerRectTouching && UpLeftOnlyExclusive(outerBoxColInfo.surfaceNormal)) ||
            (!centerRectTouching && UpLeftOnlyInclusive(outerBoxColInfo.surfaceNormal)))
        {
            cornerCirclePos.x = pPlayer->position.x + (PLAYER_WIDTH / 2.0f) - PLAYER_ROUNDED_RADIUS;
            cornerCirclePos.y = pPlayer->position.y + (PLAYER_HEIGHT / 2.0f) - PLAYER_ROUNDED_RADIUS;
            tempColInfo = SatCollisionCirclePoly(cornerCirclePos, PLAYER_ROUNDED_RADIUS,
                pTriGround->verteces, NUM_TRI_VERTECES, &UpLeftOnlyInclusive);
            if ((tempColInfo.surfaceNormal.x != 0 || tempColInfo.surfaceNormal.y != 0) &&
                tempColInfo.colDepth < retVal.colDepth)
            {
                retVal = tempColInfo;
            }
        }

        // bottom left corner circle
        if ((centerRectTouching && UpRightOnlyExclusive(outerBoxColInfo.surfaceNormal)) ||
            (!centerRectTouching && UpRightOnlyInclusive(outerBoxColInfo.surfaceNormal)))
        {
            cornerCirclePos.x = pPlayer->position.x - (PLAYER_WIDTH / 2.0f) + PLAYER_ROUNDED_RADIUS;
            cornerCirclePos.y = pPlayer->position.y + (PLAYER_HEIGHT / 2.0f) - PLAYER_ROUNDED_RADIUS;
            tempColInfo = SatCollisionCirclePoly(cornerCirclePos, PLAYER_ROUNDED_RADIUS,
                pTriGround->verteces, NUM_TRI_VERTECES, &UpRightOnlyInclusive);
            if ((tempColInfo.surfaceNormal.x != 0 || tempColInfo.surfaceNormal.y != 0) &&
                tempColInfo.colDepth < retVal.colDepth)
            {
                retVal = tempColInfo;
            }
        }

        // if none of the corner circles are colliding, double check that neither middle
        // rectangle is touching. This catches an edge case of the trangle going through
        // the middle of the player without any corner circles being touched
        if (retVal.surfaceNormal.x == 0 && retVal.surfaceNormal.y == 0 &&
            outerBoxColInfo.surfaceNormal.x != 0 && outerBoxColInfo.surfaceNormal.y != 0)
        {
            // take the smaller of these two cases
            retVal.colDepth = -FLT_MAX;

            // wide box
            rectVertArray[0].x = pPlayer->position.x - (PLAYER_WIDTH / 2.0f); // top left
            rectVertArray[0].y = pPlayer->position.y - (PLAYER_HEIGHT / 2.0f) + PLAYER_ROUNDED_RADIUS;
            rectVertArray[1].x = pPlayer->position.x + (PLAYER_WIDTH / 2.0f); // top right
            rectVertArray[1].y = pPlayer->position.y - (PLAYER_HEIGHT / 2.0f) + PLAYER_ROUNDED_RADIUS;
            rectVertArray[2].x = pPlayer->position.x + (PLAYER_WIDTH / 2.0f); // bottom right
            rectVertArray[2].y = pPlayer->position.y + (PLAYER_HEIGHT / 2.0f) - PLAYER_ROUNDED_RADIUS;
            rectVertArray[3].x = pPlayer->position.x - (PLAYER_WIDTH / 2.0f); // bottom left
            rectVertArray[3].y = pPlayer->position.y + (PLAYER_HEIGHT / 2.0f) - PLAYER_ROUNDED_RADIUS;
            tempColInfo = SatCollisionPolyPoly(rectVertArray, NUM_RECT_VERTECIES,
                pTriGround->verteces, NUM_TRI_VERTECES, &SideRectOnly);
            if ((tempColInfo.surfaceNormal.x != 0 || tempColInfo.surfaceNormal.y != 0) &&
                tempColInfo.colDepth > retVal.colDepth)
            {
                retVal = tempColInfo;
            }

            // tall box
            rectVertArray[0].x = pPlayer->position.x - (PLAYER_WIDTH / 2.0f) + PLAYER_ROUNDED_RADIUS; // top left
            rectVertArray[0].y = pPlayer->position.y - (PLAYER_HEIGHT / 2.0f);
            rectVertArray[1].x = pPlayer->position.x + (PLAYER_WIDTH / 2.0f) - PLAYER_ROUNDED_RADIUS; // top right
            rectVertArray[1].y = pPlayer->position.y - (PLAYER_HEIGHT / 2.0f);
            rectVertArray[2].x = pPlayer->position.x + (PLAYER_WIDTH / 2.0f) - PLAYER_ROUNDED_RADIUS; // bottom right
            rectVertArray[2].y = pPlayer->position.y + (PLAYER_HEIGHT / 2.0f);
            rectVertArray[3].x = pPlayer->position.x - (PLAYER_WIDTH / 2.0f) + PLAYER_ROUNDED_RADIUS; // bottom left
            rectVertArray[3].y = pPlayer->position.y + (PLAYER_HEIGHT / 2.0f);
            tempColInfo = SatCollisionPolyPoly(rectVertArray, NUM_RECT_VERTECIES,
                pTriGround->verteces, NUM_TRI_VERTECES, &TopBotRectOnly);
            if ((tempColInfo.surfaceNormal.x != 0 || tempColInfo.surfaceNormal.y != 0) &&
                tempColInfo.colDepth > retVal.colDepth)
            {
                retVal = tempColInfo;
            }
        }

        // find the correct point for the collision if there is one
        if (retVal.surfaceNormal.x != 0 || retVal.surfaceNormal.y != 0)
        {
            retVal.colPosition = findColPointPlayerTriGround(&retVal, pPlayer, pTriGround);
        }
    }

    return retVal;
}

CollisionInfo TouchingPlayer(Player* pPlayer1, Player* pPlayer2)
{
    CollisionInfo retVal = { 0 };
    float player1Left = pPlayer1->position.x - (PLAYER_WIDTH / 2.0f);
    float player1Right = pPlayer1->position.x + (PLAYER_WIDTH / 2.0f);
    float player1Top = pPlayer1->position.y - (PLAYER_HEIGHT / 2.0f);
    float player1Bot = pPlayer1->position.y + (PLAYER_HEIGHT / 2.0f);
    float player2Left = pPlayer2->position.x - (PLAYER_WIDTH / 2.0f);
    float player2Right = pPlayer2->position.x + (PLAYER_WIDTH / 2.0f);
    float player2Top = pPlayer2->position.y - (PLAYER_HEIGHT / 2.0f);
    float player2Bot = pPlayer2->position.y + (PLAYER_HEIGHT / 2.0f);

    // check if the bounding box of player1 is within the bounding box of player2
    if (player1Right >= player2Left && player1Left <= player2Right &&
        player1Top <= player2Bot && player1Bot >= player2Top)
    {
        // find the offsets from each edge of player1
        float leftOffset = player1Left - player2Right;
        float rightOffset = player2Left - player1Right;
        float topOffset = player1Top - player2Bot;
        float botOffset = player2Top - player1Bot;

        int offsetsLessThanRadius = 0;
        if (leftOffset > -2.0f * PLAYER_ROUNDED_RADIUS) offsetsLessThanRadius++;
        if (rightOffset > -2.0f * PLAYER_ROUNDED_RADIUS) offsetsLessThanRadius++;
        if (topOffset > -2.0f * PLAYER_ROUNDED_RADIUS) offsetsLessThanRadius++;
        if (botOffset > -2.0f * PLAYER_ROUNDED_RADIUS) offsetsLessThanRadius++;

        // check if 3 of 4 offsets are more than the corner radii. If so raw rectangular
        // collision can be used. Collision directions will be the 4 cardinal directions
        // and the position will be in line with the player center of mass
        if (offsetsLessThanRadius <= 1)
        {
            // this if order prioritizes touching the order: bottom, left, right, top
            if (botOffset >= leftOffset && botOffset >= rightOffset && botOffset >= topOffset)
            {
                // player2 is on the bottom
                retVal.surfaceNormal.x = 0.0f;
                retVal.surfaceNormal.y = -1.0f;
                retVal.colPosition.x = pPlayer1->position.x;
                retVal.colPosition.y = player2Top;
                retVal.colDepth = botOffset;
            }
            else if (leftOffset >= rightOffset && leftOffset >= topOffset && leftOffset >= botOffset)
            {
                // player2 is on the left
                retVal.surfaceNormal.x = 1.0f;
                retVal.surfaceNormal.y = 0.0f;
                retVal.colPosition.x = player2Right;
                retVal.colPosition.y = pPlayer1->position.y;
                retVal.colDepth = leftOffset;
            }
            else if (rightOffset >= leftOffset && rightOffset >= topOffset && rightOffset >= botOffset)
            {
                // player2 is on the right
                retVal.surfaceNormal.x = -1.0f;
                retVal.surfaceNormal.y = 0.0f;
                retVal.colPosition.x = player2Left;
                retVal.colPosition.y = pPlayer1->position.y;
                retVal.colDepth = rightOffset;
            }
            else
            {
                // player2 is on the top
                retVal.surfaceNormal.x = 0.0f;
                retVal.surfaceNormal.y = 1.0f;
                retVal.colPosition.x = pPlayer1->position.x;
                retVal.colPosition.y = player2Bot;
                retVal.colDepth = topOffset;
            }
        }
        else
        {
            // players are touching on the corners. Figure out which corner and see if the center
            // of the corner circle is close enough to touch
            Vector2 player1CornerCenter;
            Vector2 player2CornerCenter;

            if (pPlayer1->position.x <= pPlayer2->position.x &&
                pPlayer1->position.y <= pPlayer2->position.y)
            {
                // player2 is on the bottom right of player1
                player1CornerCenter.x = player1Right - PLAYER_ROUNDED_RADIUS;
                player1CornerCenter.y = player1Bot - PLAYER_ROUNDED_RADIUS;
                player2CornerCenter.x = player2Left + PLAYER_ROUNDED_RADIUS;
                player2CornerCenter.y = player2Top + PLAYER_ROUNDED_RADIUS;
            }
            else if (pPlayer1->position.x >= pPlayer2->position.x &&
                pPlayer1->position.y <= pPlayer2->position.y)
            {
                // player2 is on the bottom left of player1
                player1CornerCenter.x = player1Left + PLAYER_ROUNDED_RADIUS;
                player1CornerCenter.y = player1Bot - PLAYER_ROUNDED_RADIUS;
                player2CornerCenter.x = player2Right - PLAYER_ROUNDED_RADIUS;
                player2CornerCenter.y = player2Top + PLAYER_ROUNDED_RADIUS;
            }
            else if (pPlayer1->position.x >= pPlayer2->position.x &&
                pPlayer1->position.y >= pPlayer2->position.y)
            {
                // player2 is on the top left of player1
                player1CornerCenter.x = player1Left + PLAYER_ROUNDED_RADIUS;
                player1CornerCenter.y = player1Top + PLAYER_ROUNDED_RADIUS;
                player2CornerCenter.x = player2Right - PLAYER_ROUNDED_RADIUS;
                player2CornerCenter.y = player2Bot - PLAYER_ROUNDED_RADIUS;
            }
            else
            {
                // player2 is on the top right of player1
                player1CornerCenter.x = player1Right - PLAYER_ROUNDED_RADIUS;
                player1CornerCenter.y = player1Top + PLAYER_ROUNDED_RADIUS;
                player2CornerCenter.x = player2Left + PLAYER_ROUNDED_RADIUS;
                player2CornerCenter.y = player2Bot - PLAYER_ROUNDED_RADIUS;
            }

            // See if the two corner circles are close enough (distance <= 2*radius)
            if (Vector2DistanceSqr(player1CornerCenter, player2CornerCenter) <=
                (4 * PLAYER_ROUNDED_RADIUS * PLAYER_ROUNDED_RADIUS))
            {
                // surface normal points direclty from the circle center of player2 to the
                // circle center of player 1
                retVal.surfaceNormal = Vector2Normalize(Vector2Subtract(player1CornerCenter,
                    player2CornerCenter));

                // position is on the surface of player2
                retVal.colPosition = Vector2Add(player2CornerCenter,
                    Vector2Scale(retVal.surfaceNormal, PLAYER_ROUNDED_RADIUS));

                // depth is the 2x the radius distance minus the distance between the two
                // circle centers (negative value)
                retVal.colDepth = Vector2Distance(player1CornerCenter, player2CornerCenter) -
                    (2 * PLAYER_ROUNDED_RADIUS);
            }
            // else no collision
        }
    }

    return retVal;
}

void CalcInputsAndWorldForces(Player* pPlayer)
{
    Inputs* pInputs = &pPlayer->inputs;
    float moveInput = (pInputs->rightInput ? 1.0f : 0.0f) - (pInputs->leftInput ? 1.0f : 0.0f);

    // reset accumulated forces
    pPlayer->forces = (Vector2){ 0, 0 };

    if ((pPlayer->groundedNormal.x != 0.0f || pPlayer->groundedNormal.y != 0.0f))
    {
        // --- GROUND MOVEMENT ---
        Vector2 tangent = calcGroundTangent(pPlayer->groundedNormal);
        pPlayer->jumpFramesRemaining = PLAYER_MAX_HOLD_FRAMES;

        // Movement force along ground tangent
        if (moveInput != 0.0f)
        {
            float slopeScale = slopeSpeedScale(pPlayer->groundedNormal);
            Vector2 moveForce = Vector2Scale(tangent, moveInput * PLAYER_ACCEL_GROUND * slopeScale);
            pPlayer->forces = Vector2Subtract(pPlayer->forces, moveForce);
        }

        // give a small fraction of gravity as a force to keep the player grounded
        pPlayer->forces.y += GROUNDED_GRAVITY_Y;

        // Friction
        Vector2 frictionForce = groundFrictionForce(pPlayer, tangent);
        pPlayer->forces = Vector2Add(pPlayer->forces, frictionForce);

        // Jump
        if (pInputs->jumpInput && pPlayer->jumpFramesRemaining > 0)
        {
            Vector2 jumpDir = pPlayer->groundedNormal;
            float currentJumpForce = PLAYER_JUMP_FORCE;

            // Check if jumping opposite to the slope's horizontal direction
            if (moveInput != 0.0f && (moveInput * pPlayer->groundedNormal.x) < 0.0f)
            {
                // Opposite direction: completely vertical jump at a reduced height.
                jumpDir = (Vector2){ 0.0f, -1.0f }; // directly upwards

                // Jump force for oppsite direction will be the y component of the normal vector
                currentJumpForce *= -pPlayer->groundedNormal.y;
            }

            // Save the jump direction so extra air frames propel the player along this vector
            pPlayer->jumpNormal = jumpDir;

            Vector2 jumpForce = Vector2Scale(jumpDir, -currentJumpForce);
            pPlayer->forces = Vector2Add(pPlayer->forces, jumpForce);
            pPlayer->jumpFramesRemaining--;
        }
    }
    else
    {
        // --- AIR MOVEMENT ---
        if (!pInputs->jumpInput || pPlayer->jumpFramesRemaining == PLAYER_MAX_HOLD_FRAMES)
        {
            pPlayer->jumpFramesRemaining = 0;
        }

        if (moveInput != 0.0f)
        {
            Vector2 moveForce = { moveInput * PLAYER_ACCEL_AIR, 0.0f };
            pPlayer->forces = Vector2Add(pPlayer->forces, moveForce);
        }

        // Apply gravity
        pPlayer->forces.y += GRAVITY_Y;

        // Air friction
        Vector2 drag = airFrictionForce(pPlayer);
        pPlayer->forces = Vector2Add(pPlayer->forces, drag);

        // Jump-hold force (upwards)
        if (pInputs->jumpInput && pPlayer->jumpFramesRemaining > 0)
        {
            // Apply the jump hold force along the saved jumpNormal.
            // Using -PLAYER_JUMP_HOLD_FORCE keeps the sign convention consistent with 
            // the initial jump logic (Vector2Scale(normal, -PLAYER_JUMP_FORCE)).
            Vector2 holdForce = Vector2Scale(pPlayer->jumpNormal, -PLAYER_JUMP_HOLD_FORCE);
            pPlayer->forces = Vector2Add(pPlayer->forces, holdForce);
            pPlayer->jumpFramesRemaining--;
        }
    }
}

void ClampPlayerVelocity(Player* pPlayer)
{
    // any velocity below the minimum velocity will be treated as zero
    if (fabsf(pPlayer->velocity.x) <= PLAYER_MIN_VELOCITY &&
        fabsf(pPlayer->velocity.y) <= PLAYER_MIN_VELOCITY)
    {
        pPlayer->velocity.x = 0;
        pPlayer->velocity.y = 0;
    }

    // if there are no significant forces acting on the player, set the speed to 0
    // at a higher speed
    if (fabsf(pPlayer->forces.x) <= PLAYER_NO_FORCES_THRESH &&
        fabsf(pPlayer->forces.y) <= PLAYER_NO_FORCES_THRESH &&
        fabsf(pPlayer->velocity.x) <= PLAYER_MIN_VELOCITY_NOFORCES &&
        fabsf(pPlayer->velocity.y) <= PLAYER_MIN_VELOCITY_NOFORCES)
    {
        pPlayer->velocity.x = 0;
        pPlayer->velocity.y = 0;
    }
}

void UpdatePlayerFromColInfo(Player* pPlayer, CollisionInfo* colInfo)
{
    // do not allow any velocities in the direction of this surface
    if (Vector2DotProduct(pPlayer->velocity, colInfo->surfaceNormal) < 0)
    {
        // there is some component of the velocity pointing *into* the surface.
        // Project the velocity onto the surface normal, and subtract that component
        // so only tangential motion remains.

        Vector2 normal = Vector2Normalize(colInfo->surfaceNormal);
        float vDotN = Vector2DotProduct(pPlayer->velocity, normal);

        // Subtract the normal component (since vDotN < 0, this removes inward motion)
        pPlayer->velocity.x -= vDotN * normal.x;
        pPlayer->velocity.y -= vDotN * normal.y;
    }

    // update the groundedNormal, the normal of all the grounds the player is standing on
    // (below player and a shallow enough angle)
    if (colInfo->surfaceNormal.y <= STANDABLE_GND_Y_THRESH)
    {
        if (colInfo->surfaceNormal.y < pPlayer->groundedNormal.y)
        {
            // always choose the shallowest slope (largest mag neg y)
            pPlayer->groundedNormal = colInfo->surfaceNormal;
        }
    }
}

void UpdatePlayerCornerTrap(Player* p)
{
    // A corner trap requires at least 2 surfaces. 
    // If there is only 0 or 1, there is no trap to resolve.
    if (p->numGroundsTouched < 2)
    {
        return;
    }

    Vector2 currentVel = p->velocity;

    // Iterate through every surface the player is touching
    for (int i = 0; i < p->numGroundsTouched; i++)
    {
        Vector2 normalI = Vector2Normalize(p->groundsTouchedArray[i].surfaceNormal);
        float dotI = Vector2DotProduct(currentVel, normalI);

        // If the player is moving into this surface
        if (dotI < 0.0f)
        {
            // Project the velocity onto the surface so they slide along it
            currentVel.x -= dotI * normalI.x;
            currentVel.y -= dotI * normalI.y;

            // Now, check this newly redirected velocity against all OTHER surfaces
            for (int j = 0; j < p->numGroundsTouched; j++)
            {
                if (i == j) continue;

                Vector2 normalJ = Vector2Normalize(p->groundsTouchedArray[j].surfaceNormal);
                float dotJ = Vector2DotProduct(currentVel, normalJ);

                // If the sliding velocity now points into another surface, we are trapped.
                // We use a tiny negative epsilon (-0.001f) instead of exactly 0.0f to 
                // prevent floating-point inaccuracies from falsely triggering a dead stop 
                // when sliding across perfectly flat seams.
                if (dotJ < -PLAYER_MIN_VELOCITY)
                {
                    // The player is wedged. No movement is possible in this direction.
                    p->velocity.x = 0.0f;
                    p->velocity.y = 0.0f;
                    return;
                }
            }
        }
    }
}

void MovePlayerOutOfGround(Player* pPlayer)
{
    // move the player out in the direction of the surface normal scaled to the
    // collision depth
    if (pPlayer->numGroundsTouched == 1)
    {
        // single touching ground, simplest case
        CollisionInfo* colInfo = &pPlayer->groundsTouchedArray[0];
        pPlayer->position = Vector2Add(pPlayer->position,
            Vector2Scale(colInfo->surfaceNormal,
                PLAYER_POSITION_ADJ_PREPORTION * -colInfo->colDepth));
    }
    else if (pPlayer->numGroundsTouched > 1)
    {
        // multiple grounds touching, complex case

        // find the deepest 2 grounds. These are the only two that will be acted apon
        CollisionInfo tempColInfo;
        tempColInfo.colDepth = FLT_MAX;
        CollisionInfo* deepestColInfo = &tempColInfo;
        CollisionInfo* secondDeepestColInfo = &tempColInfo;
        for (int c = 0; c < pPlayer->numGroundsTouched; c++)
        {
            if (pPlayer->groundsTouchedArray[c].colDepth < deepestColInfo->colDepth)
            {
                secondDeepestColInfo = deepestColInfo;
                deepestColInfo = &pPlayer->groundsTouchedArray[c];
            }
            else if (pPlayer->groundsTouchedArray[c].colDepth < secondDeepestColInfo->colDepth)
            {
                secondDeepestColInfo = &pPlayer->groundsTouchedArray[c];
            }
        }

        // move out from the deepest collision as normal
        pPlayer->position = Vector2Add(pPlayer->position,
            Vector2Scale(deepestColInfo->surfaceNormal,
                PLAYER_POSITION_ADJ_PREPORTION * -deepestColInfo->colDepth));

        // for the second deepest, the player needs to be moved by a different amount
        // perpendicular to the surface normal of the deepest
        Vector2 moveDir;
        float newSecondDeepestDepth;
        float moveDist;
        float tempDotProd;

        // there are two vectors tangent to the surface normal, we need the one that
        // is facing the same direction as the second deepest normal
        moveDir = calcGroundTangent(deepestColInfo->surfaceNormal);
        if (Vector2DotProduct(secondDeepestColInfo->surfaceNormal, moveDir) < 0.0f)
        {
            moveDir = Vector2Scale(moveDir, -1.0f);
        }

        // the depth of the second deepest will be different because of the move from
        // the deepest ground
        newSecondDeepestDepth = secondDeepestColInfo->colDepth - (deepestColInfo->colDepth *
            Vector2DotProduct(deepestColInfo->surfaceNormal, secondDeepestColInfo->surfaceNormal));

        // the move distance is going to be increased by a factor of 1 / dot(2n Deepest, moveDir)
        tempDotProd = Vector2DotProduct(secondDeepestColInfo->surfaceNormal, moveDir);
        if (tempDotProd <= 0)
        {
            // something is wrong, dont move
            moveDist = 0;
        }
        else
        {
            moveDist = newSecondDeepestDepth / tempDotProd;
        }

        // make the move
        pPlayer->position = Vector2Add(pPlayer->position,
            Vector2Scale(moveDir, PLAYER_POSITION_ADJ_PREPORTION * -moveDist));
    }
}

void HandlePlayersColliding(Player* p1, Player* p2, CollisionInfo* colInfo)
{
    // TODO race condition when one player pushes another player into a wall on
    // an upward slope

    // update velocities elastically
    float energy;
    Vector2 relVelocity = Vector2Subtract(p1->velocity, p2->velocity);
    energy = -(1.0f + PLAYER_COLLISION_ELASTICITY) * Vector2DotProduct(relVelocity, colInfo->surfaceNormal);
    energy = energy / ((1.0f / p1->mass) + (1.0f / p2->mass));
    p1->velocity = Vector2Add(p1->velocity, Vector2Scale(colInfo->surfaceNormal, (energy / p1->mass)));
    p2->velocity = Vector2Add(p2->velocity, Vector2Scale(colInfo->surfaceNormal, (-energy / p2->mass)));

    if (p1->numGroundsTouched < p2->numGroundsTouched)
    {
        // player2 is touching more grounds than player1. Only move player1
        p1->position = Vector2Add(p1->position,
            Vector2Scale(colInfo->surfaceNormal,
                PLAYER_POSITION_ADJ_PREPORTION * -colInfo->colDepth));
    }
    else if (p2->numGroundsTouched < p1->numGroundsTouched)
    {
        // player1 is touching more grounds than player2. Only move player1
        p2->position = Vector2Add(p2->position,
            Vector2Scale(colInfo->surfaceNormal,
                PLAYER_POSITION_ADJ_PREPORTION * colInfo->colDepth));
    }
    else
    {
        // both players are touching the same number of grounds. Dont give priority
        // to player movement
        p1->position = Vector2Add(p1->position,
            Vector2Scale(colInfo->surfaceNormal,
                0.5 * PLAYER_POSITION_ADJ_PREPORTION * -colInfo->colDepth));
        p2->position = Vector2Add(p2->position,
            Vector2Scale(colInfo->surfaceNormal,
                0.5 * PLAYER_POSITION_ADJ_PREPORTION * colInfo->colDepth));
    }
}

void DrawPlayer(Player* pPlayer)
{
    // tall rectangle
    DrawRectangle(pPlayer->position.x - (PLAYER_WIDTH / 2.0f) + PLAYER_ROUNDED_RADIUS,
        pPlayer->position.y - (PLAYER_HEIGHT / 2.0f),
        PLAYER_WIDTH - (2 * PLAYER_ROUNDED_RADIUS), PLAYER_HEIGHT, pPlayer->color);

    // wide rectangle
    DrawRectangle(pPlayer->position.x - (PLAYER_WIDTH / 2.0f),
        pPlayer->position.y - (PLAYER_HEIGHT / 2.0f) + PLAYER_ROUNDED_RADIUS,
        PLAYER_WIDTH, PLAYER_HEIGHT - 2 * PLAYER_ROUNDED_RADIUS, pPlayer->color);

    // top left corner circle
    DrawCircle(pPlayer->position.x - (PLAYER_WIDTH / 2.0f) + PLAYER_ROUNDED_RADIUS,
        pPlayer->position.y - (PLAYER_HEIGHT / 2.0f) + PLAYER_ROUNDED_RADIUS,
        PLAYER_ROUNDED_RADIUS, pPlayer->color);

    // top right corner circle
    DrawCircle(pPlayer->position.x + (PLAYER_WIDTH / 2.0f) - PLAYER_ROUNDED_RADIUS,
        pPlayer->position.y - (PLAYER_HEIGHT / 2.0f) + PLAYER_ROUNDED_RADIUS,
        PLAYER_ROUNDED_RADIUS, pPlayer->color);

    // bottom left corner circle
    DrawCircle(pPlayer->position.x - (PLAYER_WIDTH / 2.0f) + PLAYER_ROUNDED_RADIUS,
        pPlayer->position.y + (PLAYER_HEIGHT / 2.0f) - PLAYER_ROUNDED_RADIUS,
        PLAYER_ROUNDED_RADIUS, pPlayer->color);

    // bottom right corner circle
    DrawCircle(pPlayer->position.x + (PLAYER_WIDTH / 2.0f) - PLAYER_ROUNDED_RADIUS,
        pPlayer->position.y + (PLAYER_HEIGHT / 2.0f) - PLAYER_ROUNDED_RADIUS,
        PLAYER_ROUNDED_RADIUS, pPlayer->color);

    // draw all of the collision data as lines for collisions direction and dots
    // for collision position
    for (int c = 0; c < pPlayer->numGroundsTouched; c++)
    {
        CollisionInfo* info = &pPlayer->groundsTouchedArray[c];
        DrawLineEx(info->colPosition,
            Vector2Add(info->colPosition, Vector2Scale(info->surfaceNormal, COLLISION_INFO_LEN)),
            COLLISION_INFO_THICKNESS, COLLISION_INFO_COLOR);

        DrawCircleV(info->colPosition, COLLISION_INFO_RADIUS, COLLISION_INFO_COLOR);
    }

    // draw the grounded normal if it exists
    if (pPlayer->groundedNormal.x != 0 && pPlayer->groundedNormal.y != 0)
    {
        Vector2 normal = pPlayer->groundedNormal;
        DrawLineEx(pPlayer->position,
            Vector2Add(pPlayer->position, Vector2Scale(normal, COLLISION_INFO_LEN)),
            COLLISION_INFO_THICKNESS, GROUNDED_NORMAL_COLOR);

        DrawCircleV(pPlayer->position, COLLISION_INFO_RADIUS, GROUNDED_NORMAL_COLOR);
    }
}

// *****PRIVATE FUNCTIONS*****

static Vector2 findColPointPlayerTriGround(CollisionInfo* pColInfo, Player* pPlayer, TriGround* pTriGound)
{
    // use the player bounding box to find the location of the collision
    Vector2 retVal; // return the collision point
    Vector2 rectVertArray[NUM_RECT_VERTECIES];
    Vector2 triEdge1[2]; // the first triangle edge detected
    int triEdgeIndex;
    Vector2 colPoint1; // the first collision point detected
    Vector2 tempVec;
    int numCollisions = 0;

    rectVertArray[0].x = pPlayer->position.x - (PLAYER_WIDTH / 2.0f); // top left
    rectVertArray[0].y = pPlayer->position.y - (PLAYER_HEIGHT / 2.0f);
    rectVertArray[1].x = pPlayer->position.x + (PLAYER_WIDTH / 2.0f); // top right
    rectVertArray[1].y = pPlayer->position.y - (PLAYER_HEIGHT / 2.0f);
    rectVertArray[2].x = pPlayer->position.x + (PLAYER_WIDTH / 2.0f); // bottom right
    rectVertArray[2].y = pPlayer->position.y + (PLAYER_HEIGHT / 2.0f);
    rectVertArray[3].x = pPlayer->position.x - (PLAYER_WIDTH / 2.0f); // bottom left
    rectVertArray[3].y = pPlayer->position.y + (PLAYER_HEIGHT / 2.0f);

    // run through the edge collision options
    for (int k = 0; k < NUM_TRI_VERTECES; k++)
    {
        for (int c = 0; c < NUM_RECT_VERTECIES; c++)
        {
            if (CheckCollisionLines(
                pTriGound->verteces[k],
                pTriGound->verteces[(k + 1) % NUM_TRI_VERTECES],
                rectVertArray[c],
                rectVertArray[(c + 1) % NUM_RECT_VERTECIES],
                &tempVec))
            {
                // these two edges are colliding
                if (numCollisions == 0)
                {
                    // this is the first collision. Save what triangle edge was touching
                    numCollisions++;
                    triEdge1[0] = pTriGound->verteces[k];
                    triEdge1[1] = pTriGound->verteces[(k + 1) % NUM_TRI_VERTECES];
                    triEdgeIndex = k;
                    colPoint1 = tempVec;
                }
                else
                {
                    // this is the second collision. Check if it was the same tri edge
                    if (k == triEdgeIndex)
                    {
                        // this was the same triEdge. The collision point is the average of the
                        // two collision points
                        retVal.x = (colPoint1.x + tempVec.x) / 2;
                        retVal.y = (colPoint1.y + tempVec.y) / 2;
                        return retVal;
                    }
                    else
                    {
                        // this is a different triEdge. The collision point is the common vertex
                        // between the two edges
                        if ((triEdge1[0].x == pTriGound->verteces[k].x &&
                            triEdge1[0].y == pTriGound->verteces[k].y) ||
                            (triEdge1[0].x == pTriGound->verteces[(k + 1) % NUM_TRI_VERTECES].x &&
                                triEdge1[0].y == pTriGound->verteces[(k + 1) % NUM_TRI_VERTECES].y))
                        {
                            return triEdge1[0];
                        }
                        else
                        {
                            return triEdge1[1];
                        }
                    }
                }
            }
        }
    }

    // these 2 cases should never be hit, but handle them anyway
    if (numCollisions == 1)
    {
        retVal = colPoint1;
    }
    else
    {
        // final fallback
        retVal = pColInfo->colPosition;
    }

    return retVal;
}

// Tangent to a ground normal (points "rightward" along slope)
static Vector2 calcGroundTangent(Vector2 normal)
{
    Vector2 tangent = (Vector2){ normal.y, -normal.x };
    return Vector2Normalize(tangent);
}

// Scales ground movement by slope angle (flatter = faster)
static float slopeSpeedScale(Vector2 normal)
{
    // When ground is flat (normal = (0, -1)), dot = 1 → full speed.
    // When near vertical wall, dot = 0 → no movement.
    float speedScaler = fabsf(Vector2DotProduct(normal, (Vector2) { 0, -1 }));
    return speedScaler;
}

// Apply ground friction as a force opposing tangential velocity
static Vector2 groundFrictionForce(Player* p, Vector2 tangent)
{
    float tangentVel = Vector2DotProduct(p->velocity, tangent);
    Vector2 friction = Vector2Scale(tangent, -tangentVel * PLAYER_FRICTION_GROUND);
    return friction;
}

// Apply air drag as a force opposing velocity
static Vector2 airFrictionForce(Player* p)
{
    return Vector2Scale(p->velocity, -PLAYER_FRICTION_AIR);
}


// End of Player.c