// GroundVehicle: update, render and shadows, save / load and refit.
// Declared in the class headers; shared names in gvehicl_internal.h.
#include "gvehicl_internal.h"
#include "vehicle_name.h"

//---------------------------------------------------------------------------
long GroundVehicle::update (void)
{
	if (withdrawing && (pilot->getStatus() == WARRIOR_STATUS_WITHDRAWN)) 
	{
		setTangible(false);
		releasePathLocks();
		return(1);
	}

	if (refitBuddyWID && !ObjectManager->getByWatchID(refitBuddyWID)) {
		refitBuddyWID = 0;
		refitting = false;
	}
	if (recoverBuddyWID && !ObjectManager->getByWatchID(recoverBuddyWID))
		recoverBuddyWID = 0;

	if ( Team::home == getTeam() )
		((ObjectAppearance*)appearance)->pilotNameID = getPilot()->descID;
	else if ( MPlayer )
	{
		strcpy( ((ObjectAppearance*)appearance)->pilotName, (commanderId > -1) ? MPlayer->playerInfo[commanderId].name : " " );
	}
	else
		((ObjectAppearance*)appearance)->pilotNameID = getPilot()->descID;

	positionNormal = land->getTerrainNormal(position);

	updatePathLock(false);

	if (timeToClearSelection != 0.0 && scenarioTime > timeToClearSelection)
	{
		timeToClearSelection = 0.0;
		setSelected(false);
		setTargeted(false);
	}

	bool inView = false;
	
	if (isDestroyed() && (timeLeft < 0.0))
	{
		setTangible(false);
		appearance->setSensorLevel(0);

		//--------------------------------------------------------
		// Update the dynamics and position here during destruct
		if (!deadByCrushed)
		{
			float speed = glm::length(dVel);
			if (speed)
			{
				glm::vec3 velDiff = dAcc;
				velDiff *= frameLength;
				dVel = dVel + velDiff;
				speed = glm::length(dVel); 
				if (speed < Stuff::SMALL)
				{
					dVel.x = dVel.y = dVel.z = 0.0;
				}
				
				glm::vec3 posDiff = dVel;
				posDiff *= frameLength;
				position = position + posDiff;
				float elev = land->getTerrainElevation(position); 
				if (position.z < elev)
				{
					position.z = elev;
					dRacc = glm::vec3(0.0f);
					dRVel = glm::vec3(0.0f);
					dTime -= frameLength;
					if (dTime < 0.0)
						dVel.x = dVel.y = dVel.z = 0.0;
				}
				
				glm::vec3 rvDiff = dRacc;
				rvDiff *= frameLength;
				dRVel = dRVel + rvDiff;
				
				glm::vec3 rotDiff = dRVel;
				rotDiff *= frameLength;
				dRot = dRot + rotDiff;
			}
		}
		else
		{
			float elev = land->getTerrainElevation(position); 
			if (position.z < elev)
			{
				position.z = elev;
			}
		}
	
		updateAnimations();		//Keep calling so they stop moving!
		
		if (appearance)
		{
			rotation = dRot.y;

			long relationship = 0;
			if (getTeamId() == Team::home->getId())
			{
				//Two Possibilities.  Either we have the same commander or we don't.
				// If we do, we are on the same "team", if not we are ALLIES!!!
				if (getCommanderId() != Commander::home->getId())
				{
					relationship = 1;
				}
			}
			else
			{
				relationship = 2;
			}

			appearance->setObjectParameters(position, rotation, drawFlags, teamId,relationship);
			appearance->setMoverParameters(turretRotation,dRot.x,dRot.z,!pathLocks);
			inView = appearance->recalcBounds();
			appearance->setObjStatus(getStatus());
	
			if (inView)
			{
				appearance->update();
				windowsVisible = turn;
			}
			
			if ( attackRange == FIRERANGE_CURRENT && !isDisabled() )
			{
				mcTextureManager->addTriangle(holdFireIconHandle,MC2_DRAWALPHA);
				mcTextureManager->addTriangle(holdFireIconHandle,MC2_DRAWALPHA);
			}
		}
			
 		return(true);
	}
	else if (isDestroyed() && timeLeft >= 0.0)
	{
		setTangible(false);
		appearance->setSensorLevel(0);
		timeLeft -= frameLength;
		if (timeLeft < 0.0)
		{
			//-------------------------------------------------------------
			// Vehicle is a stopped hulk on the terrain.  No More updates.
			// When we know how to change to destroyed appearance, put code here.
			// Nevermind that, keep the damned thing from disappearing!!
			updateAnimations();		//Keep calling so they stop moving!
			
			if (appearance)
			{
				rotation = dRot.y;
				long relationship = 0;
				if (getTeamId() == Team::home->getId())
				{
					//Two Possibilities.  Either we have the same commander or we don't.
					// If we do, we are on the same "team", if not we are ALLIES!!!
					if (getCommanderId() != Commander::home->getId())
					{
						relationship = 1;
					}
				}
				else
				{
					relationship = 2;
				}

				appearance->setObjectParameters(position, rotation, drawFlags, teamId,relationship);
				appearance->setMoverParameters(turretRotation,dRot.x,dRot.z,!pathLocks);
				inView = appearance->recalcBounds();
				appearance->setObjStatus(getStatus());
		
				if (inView)
				{
					appearance->update();
					windowsVisible = turn;
				}
				
				if ( attackRange == FIRERANGE_CURRENT && !isDisabled() )
				{
					mcTextureManager->addTriangle(holdFireIconHandle,MC2_DRAWALPHA);
					mcTextureManager->addTriangle(holdFireIconHandle,MC2_DRAWALPHA);
				}
			}
 
			//------------------------------------------------
			// Blow the Vehicle and leave the hulk next frame
			if (!appearance->playDestruction())
			{
				if (((GroundVehicleTypePtr)getObjectType())->explDmg > 0.0f)
					ObjectManager->createExplosion(SPLASH_VEHICLE_EXPLOSION_ID,NULL,position, ((GroundVehicleTypePtr)getObjectType())->explDmg,((GroundVehicleTypePtr)getObjectType())->explRad);
				else if (pathLocks)
				{
					ObjectManager->createExplosion(VEHICLE_EXPLOSION_ID,NULL,position, 0.0f,0.0f);
				}
				else
				{
					if (RollDice(25))
					{
						ObjectManager->createExplosion(INFANTRY_BLOOD_EFFECT,NULL,position, 0.0f,0.0f);
					}
					else
					{
						ObjectManager->createExplosion(INFANTRY_BOOM_EFFECT,NULL,position, 0.0f,0.0f);
					}
				}
					
				craterManager->addCrater(CRATER_4,position,RandomNumber(180));
			}

			exploding = true;

			//------------------------------------------------------------
			//Throw the vehicle up into the air and spin it for coolness.
			/*
			if ((dAcc.z == 0.0) && !deadByCrushed)
			{
				//Calc initial Velocity, rotation and set Acceleration to down in World.
				long xlatBase = 12.0f + 50.0 / tonnage / 2.0f;
				long upBase = 25.0f + 100.0 / tonnage;
				long rotBase = 25.0f + 100.0 / tonnage;
				dVel.x = RandomNumber(xlatBase * 2.0) - xlatBase;
				dVel.y = RandomNumber(xlatBase * 2.0) - xlatBase;
				dVel.z = RandomNumber(upBase) + upBase;
				
				dRVel.x = RandomNumber(rotBase * 2.0) - rotBase;
				dRVel.y = RandomNumber(rotBase * 2.0) - rotBase;
				dRVel.z = RandomNumber(rotBase * 2.0) - rotBase;
				
				dRot = glm::vec3(0.0f);
				
				dAcc.x = dVel.x * 0.1f;
				dAcc.y = dVel.y * 0.1f;
				dAcc.z = dVel.z * 0.5f;
				dAcc = -dAcc;
				
				dRacc.x = dRVel.x * 0.1f;
				dRacc.y = dRVel.y * 0.1f;
				dRacc.z = dRVel.z * 0.1f;
				dRacc = -dRacc;
				
				dTime = 4.0f;
			}
			*/
			
			//-----------------------------------------------------------------
			// Create a Marine with the Vehicle Brain to run away from vehicle
			if (!MPlayer && getAwake())
				createVehiclePilot();
			//-----------------------------------------------------------------
			
			return(1);
		}
	}
	else if (getAwake() && !isDisabled())
	{
		#ifdef MC_PROFILE
		QueryPerformanceCounter(startCk);
		#endif

		//-----------------------------------------------------
		// Not destroyed nor disabled yet, so update our LOS...
		GroundVehicleTypePtr vehicleType = (GroundVehicleTypePtr)ObjectManager->getObjectType(typeHandle);ObjectManager->getObjectType(typeHandle);
		if (getTeam())	   //Vehicle Pilots are just out there.  They do not help anyone with LOS!!!
			getTeam()->markSeen(position,vehicleType->LOSFactor);
		markDistanceMoved = 0.0;
	}
	else if (isDisabled() && timeLeft)
	{
		if (!startDisabled) {
#ifdef USE_SMOKE
			if (dmgSmoke)
			{
				dmgSmoke->setOwner(this);
				dmgSmoke->setOwnerPosition(position);
				dmgSmoke->setOwnerVelocity(velocity);
				dmgSmoke->update();
				timeLeft -= frameLength;
				if (timeLeft <= -30.0)
				{
					delete dmgSmoke;
					dmgSmoke = NULL;
				}
			}
#endif
		}
	}
	
	((ObjectAppearance*)appearance)->pilotNameID = IDS_NOPILOT;
	control.update(this);
	
	#ifdef MC_PROFILE
	QueryPerformanceCounter(endCk);
	srCtrlUpd += (endCk.LowPart - startCk.LowPart);
	#endif

	#ifdef MC_PROFILE
	QueryPerformanceCounter(startCk);
	#endif

	// A car of a train (code/train.h) does not drive: the train says where
	// it stands. False for every vehicle of a mission without a train.
	mc2::train::Pose railPose;
	float railSpeed = 0.0f;
	const bool onRails = mc2::train::carPose(this, railPose, railSpeed);

	bool emergencyStop = false;
	if (!isDisabled() && !onRails)
		emergencyStop = crashAvoidanceSystem();

	#ifdef MC_PROFILE
	QueryPerformanceCounter(endCk);
	srDyneUpd += (endCk.LowPart - startCk.LowPart);
	#endif

	//--------------------------------------------------------------------
	// At this point, the other updates have completed, its time to
	// apply the velocity and rotations to the mech.
	// NOTE:
	// All positions in the game are in World Units.  All velocities
	// are in Meters/sec.  This is to provide easy data entry for designers
	// We can't store positions as meters because terrain tiles are fixed
	// pixel(world unit) sizes which would require a boatload of math
	// with its crazy floating point inconsistencies.  This will mess up
	// the terrain.  So, whenever you want a position derived from
	// a velocity, multiply velocity by worldUnitsPerMeter.

	#ifdef MC_PROFILE
	QueryPerformanceCounter(startCk);
	#endif

	float velMag = 0.0;
	if (!emergencyStop)
		velMag = velocityMag;


	// inView is only ever set by now on a destroyed vehicle, and a multiplayer
	// host's view must not change the game.
	if (withdrawing && (!inView || isNetHost()) && (pilot->getStatus() != WARRIOR_STATUS_WITHDRAWN))
		getObjectType()->handleDestruction(this, NULL);

	//We are a vehicle pilot.  Whack us when we are no longer in view.
	if (isVehiclePilot && (!inView || isNetHost()))
		setExists(false);

	//We are a Vehicle Pilot. Check If I have nothing to do.  If not, move 'em out!
	if (isVehiclePilot && (pilot->getCurTacOrder()->code == TACTICAL_ORDER_NONE) )
	{
		glm::vec3 location;
		location = glm::vec3(0.0f);

		pilot->orderMoveToPoint (false, true, ORDER_ORIGIN_PLAYER, location, -1, TACORDER_PARAM_RUN);
	}

	#ifdef MC_PROFILE
	QueryPerformanceCounter(endCk);
	srApprUpd += (endCk.LowPart - startCk.LowPart);
	QueryPerformanceCounter(startCk);
	#endif

	if (teleportPosition.x > -999990.0) {
		setPosition(teleportPosition);
		teleportPosition.x = -999990.0;
		teleportPosition.y = -999990.0;
		teleportPosition.z = -999990.0;
	}

	//-----------------------------------------------------
	// Terrain Angle should effect movement speed.
	// This is accomplished by finding the angle between
	// the normal to the tile and the vehicle's J vector.
	// This angle will be less than 90 if the vehicle is going uphill
	// and greater than 90 if the vehicle is going downhill.
	glm::vec3 vel = getRotationVector();
	if (velMag > Stuff::SMALL)
	{
		glm::vec3 worldK;

		worldK = land->getTerrainNormal(position);

		Rotate(worldK,rotation);

		//------------------------------------------------
		// Find Pitch.
		glm::vec3 pitchK;
		pitchK = worldK;
		pitchK.x = 0.0f;
		pitchK = glm::normalize(pitchK);

		glm::vec3 up;
		up.x = up.y = 0.0f;
		up.z = 1.0f;

		float pitchAngle = glm::dot(up, pitchK);
		pitchAngle = acos(pitchAngle) * RADS_TO_DEGREES;
		if (pitchK.y < 0.0f)
			pitchAngle = -pitchAngle;

		bool useHillFactor = (moveLevel == 0) || (!GameMap->getShallowWater(cellPositionRow, cellPositionCol) && !GameMap->getDeepWater(cellPositionRow, cellPositionCol));
		if (useHillFactor) {
			float pitch = sin(pitchAngle * DEGREES_TO_RADS);
			if ( (pitch != 0.0f))
			{
				float hillFactor = pitch * velMag * gvHillSpeedFactor;
				velMag -= hillFactor;
				if (velMag < hillFactor)
					velMag = 2.0;
			}
		}
	}

	float velMult = velMag * frameLength;
	if (velMult > DistanceToWaypoint)
		velMult = DistanceToWaypoint;
	vel *= velMult * worldUnitsPerMeter;

	if (onRails)
	{
		// this tick's step is whatever puts the car on its place on the track
		rotation = railPose.rotation;
		control.settings.groundVehicle.rotate = 0.0f;
		vel = glm::vec3(railPose.at.x - position.x, railPose.at.y - position.y, 0.0f);
	}

	{
		glm::vec3 newPosition;
		newPosition = position + vel;
		newPosition.z = land->getTerrainElevation(newPosition);
		if ((moveLevel == 1) && (newPosition.z < Terrain::waterElevation))
			newPosition.z = Terrain::waterElevation;
		int newCellRow = 0;
		int newCellCol = 0;
		int tileRow = 0;
		int tileCol = 0;
		land->worldToTileCell(newPosition, tileRow, tileCol, newCellRow, newCellCol);
	}

	setVelocity(vel);

	markDistanceMoved += glm::length(vel);

	glm::vec3 newPosition;
	newPosition = position + vel;
	newPosition.z = land->getTerrainElevation(newPosition);
	if ((moveLevel == 1) && (newPosition.z < Terrain::waterElevation))
		newPosition.z = Terrain::waterElevation;

	if (newMoveChunk) {
		if (!statusChunk.jumpOrder) {
			//------------------------------------------------------------
			// If we're too far from where we should be, perhaps we should
			// just warp to it...
			glm::vec3 correctPos;
			land->cellToWorld(moveChunk.stepPos[0][0], moveChunk.stepPos[0][1], correctPos);
			correctPos.z = 0.0;
			glm::vec3 curPos = position;
			curPos.z = 0.0;
			curPos = curPos - correctPos;
			float posDelta = glm::length(curPos);
			// MoveChunk::unpack has refused a cell off the map
			if (posDelta > MPlayer->warpFactor)
				newPosition = correctPos;
				//vel.Subtract(correctPos, curPos);
		}
		newMoveChunk = false;
	}
	
	setPosition(newPosition);
	updateTurret(NewRotation);

	updateDynamics();
	// for the car's wheels: updateDynamics has just run the speed down to
	// the throttle's, which a car does not use
	if (onRails && !isDisabled())
		velocityMag = fabs(railSpeed);

	if (!isDisabled())
		updatePathLock(true);

	sweepTime += frameLength;
	mineCheck();
	if (!MPlayer || MPlayer->isServer()) 
	{
		if (mineLayer != 0)
		{
			if (pilot->getCurTacOrder()->moveParams.mode == MOVE_MODE_MINELAYING)
			{
				if ((cellPositionRow != cellRowToMine) || (cellPositionCol != cellColToMine))
				{
					timeInCurrent += frameLength;

					if (timeInCurrent > MineWaitTime)
					{
						cellRowToMine = cellPositionRow;
						cellColToMine = cellPositionCol;
						timeInCurrent = 0.0f;

						//-----------------------------------------------
						// Used to check for mines.  Now just lays them.
						// Always 1 and it always replaces current mine data.
						// Everyone can see mines now!
						GameMap->setMine(cellRowToMine, cellColToMine, 1);
						
						if (MPlayer) {
							MPlayer->addMineChunk(cellRowToMine,
												  cellColToMine,
												  1,
												  1,
												  0);
						}
						WeaponShotInfo shot;
						shot.init(0, -2, 1.0, GROUNDVEHICLE_LOCATION_TURRET, 0);
						handleWeaponHit(&shot, MPlayer != NULL);
					}
				}
			}
		}
		
		if (aerospaceSpotter)
		{
			//Drop airstrikes here.
			GameObjectPtr curTarget = pilot->getCurrentTarget();
			float dist = 0.0f;
			if (curTarget) 
			{
				glm::vec3 distance;
				distance = curTarget->getPosition() - getPosition();
				dist = glm::length(distance);
				dist *= metersPerWorldUnit;
			}

			if (curTarget && (dist <= WeaponRanges[WEAPON_RANGE_MEDIUM][1]) && lineOfSight(curTarget))
			{
				timeInCurrent += frameLength;
				if (timeInCurrent > StrikeWaitTime)
				{
					timeInCurrent = 0.0f;
					
					CallArtillery (getCommander()->getId(), ARTILLERY_LARGE, curTarget->getPosition(), StrikeTimeToImpact, false);
				}
			}
		}
	}

	//------------------------------------------------------------------------------
	// Now that we have our new position, glue mech to terrain by
	// changing z to match terrainElevation at that point, IF VEHICLE IS VISIBLE!!!!
	float zPos = land->getTerrainElevation(position);
	position.z = zPos;
	if ((moveLevel == 1) && (zPos < MapData::waterDepth))
		position.z = MapData::waterDepth;
 
	if (!isDestroyed() || (timeLeft > 0.0))
	{
		if (appearance)
		{
			updateAnimations();

			long relationship = 0;
			if (getTeamId() == Team::home->getId())
			{
				//Two Possibilities.  Either we have the same commander or we don't.
				// If we do, we are on the same "team", if not we are ALLIES!!!
				if (getCommanderId() != Commander::home->getId())
				{
					relationship = 1;
				}
			}
			else
			{
				relationship = 2;
			}

			appearance->setObjectParameters(position, rotation, drawFlags, teamId,relationship);
			appearance->setMoverParameters(turretRotation,0.0f,0.0f,!pathLocks);
			inView = appearance->recalcBounds();
			appearance->setObjStatus(getStatus());
	
			//Start and stop the water wakes here.
			int watercellR, watercellC;
			land->worldToCell(position,watercellR, watercellC);
			if (GameMap->getDeepWater(watercellR, watercellC) || 
				GameMap->getShallowWater(watercellR, watercellC))
			{
				appearance->startWaterWake();
			}
			else
			{
				appearance->stopWaterWake();
			}
			
			//Check if we need to start or stop activity in appearance
			if (pilot->getCurTacOrder()->moveParams.mode == MOVE_MODE_MINELAYING)
			{
				appearance->startActivity(MINELAYER_EFFECT_ID,true);
			}
			else if (refitBuddyWID && (appearance->getCurrentGestureId() == 4))
			{
				appearance->startActivity(REPAIR_VEHICLE_EFFECT_ID,true);
				soundSystem->playDigitalSample(REPAIRBAY_FX,getPosition(),false);
			}
			else
			{
				appearance->stopActivity();
			}
			
 			//if (inView)		//Must do this regardless of inView.
			{
				//-----------------------------------------------------	
				//Must save sensor data HERE now so fades happen OK.
				if (getTeamId() != Team::home->getId())
				{
					//---------------------------------------------------------------
					conStat = getContactStatus(Team::home->getId(), true);
			
					if ((conStat == CONTACT_VISUAL) || isDestroyed() || isDisabled() || allMoversShown() || (MPlayer && MPlayer->allUnitsDestroyed[MPlayer->commanderID]))
					{
						if (alphaValue != 0xff)
						{
							fadeTime += frameLength;
							if (fadeTime > ContactFadeTime)
							{
								fadeTime = ContactFadeTime;
								alphaValue = 0xff;
							}
							else
							{
								float fadeValue = fadeTime / ContactFadeTime * 255.0f;
								alphaValue = fadeValue;
							}
						}
						
						appearance->setAlphaValue(alphaValue);
						appearance->setSensorLevel(0);
					}
					else	//Pretty much anything else is fading out.
					{
						if (alphaValue != 0x0)
						{
							//We are fading.  Move it down.
							fadeTime -= frameLength;
							if (fadeTime < 0.0f)
							{
								fadeTime = 0.0f;
								alphaValue = 0x0;
							}
							else
							{
								float fadeValue = fadeTime / ContactFadeTime * 255.0f;
								alphaValue = fadeValue;
							}
						}
						
						appearance->setAlphaValue(alphaValue);
						
						if (conStat == CONTACT_SENSOR_QUALITY_1)
						{
							appearance->setSensorLevel(1);
						}
						else if (conStat == CONTACT_SENSOR_QUALITY_2)
						{
							appearance->setSensorLevel(2);
						}
						else if (conStat == CONTACT_SENSOR_QUALITY_3)
						{
							appearance->setSensorLevel(3);
						}
						else if (conStat == CONTACT_SENSOR_QUALITY_4)
						{
							appearance->setSensorLevel(4);
						}
					}
				}
				else
				{
					if (isOnGui)
					{
						alphaValue = 0xff;
						appearance->setAlphaValue(alphaValue);
					}
				}
				
				appearance->setVisibility(true,true);
				appearance->update();
				windowsVisible = turn;
				
				if ( attackRange == FIRERANGE_CURRENT && !isDisabled() )
				{
					mcTextureManager->addTriangle(holdFireIconHandle,MC2_DRAWALPHA);
					mcTextureManager->addTriangle(holdFireIconHandle,MC2_DRAWALPHA);
				}
			}
		}

		setTangible(true);
	}

	//-------------------------------------------------------------------------------
	// Let the moverBlockList know which block the Mech is in for Collision Purposes
	float xCoord = position.x - Terrain::mapTopLeft3d.x;
	float yCoord = Terrain::mapTopLeft3d.y + position.y ;

	float divisor = (Terrain::verticesBlockSide * Terrain::worldUnitsPerVertex);
	xCoord /= divisor;
	yCoord /= divisor;

	long blockNumber = float2long(xCoord) + (float2long(yCoord) * Terrain::blocksMapSide);
	addMoverToList(blockNumber);

		#ifdef MC_PROFILE
		QueryPerformanceCounter(endCk);

		srObjtUpd += (endCk.LowPart - startCk.LowPart);
		#endif

	if (getDebugFlag(OBJECT_DFLAG_DISABLE))
		disable(DEBUGGER_DEATH);
		
	return(1);		//Vehicle is still around,  false means whack this vehicle from list.
}

//---------------------------------------------------------------------------------
void GroundVehicle::renderShadows (void)
{
	if (Terrain::IsGameSelectTerrainPosition(position))
	{
		if ((getStatus() != OBJECT_STATUS_DESTROYED) && (getStatus() != OBJECT_STATUS_DISABLED))
		{
			if (getTeamId() != Team::home->getId())
			{
				//---------------------------------------------------------------
				// DO Sensor contact stuff here.  GLENN, Update with new whatevers when done and let me know!
				// -fs
				long cStat = conStat;
		
				if (cStat == CONTACT_VISUAL)
				{
					appearance->renderShadows();
				}
			}
			else		//We are Home Team and we always see ourselves.
			{
				appearance->renderShadows();
			}
		}
	}
}	

//----------------------------------------------------------------------------------

// The label of a sensor contact known only by its weight.
static long sensorVehicleClassId (float tonnage)
{
	if (tonnage <= 40)
		return IDS_SENSOR_LIGHT_VEHICLE;
	if (tonnage <= 65)
		return IDS_SENSOR_MEDIUM_VEHICLE;
	return IDS_SENSOR_HEAVY_VEHICLE;
}

void GroundVehicle::render (void) 
{
	if (Terrain::IsGameSelectTerrainPosition(position))
	{
		if (teamId != Team::home->getId())
		{
			long cStat = conStat;
	
			if ((cStat == CONTACT_VISUAL) || isDestroyed() || isDisabled() || allMoversShown() || (MPlayer && MPlayer->allUnitsDestroyed[MPlayer->commanderID]))
			{
				float barStatus = getTotalEffectiveness();
				
				DWORD color = 0xff7f7f7f;
				if ((teamId > -1) && (teamId < 8)) {
					if (getTeam()->isFriendly(Team::home))
						color = SB_GREEN;
					else if (getTeam()->isEnemy(Team::home))
						color = SB_RED;
					else
						color = SB_BLUE;
				}
					
				appearance->setBarColor(color);
				appearance->setBarStatus(barStatus);
				appearance->setObjectNameId(descID);
				appearance->render();
			}
			else if (cStat == CONTACT_SENSOR_QUALITY_1)
			{
				appearance->setBarColor(SB_RED);
				appearance->render();
				
				//No more text help at this quality level
			}
			else if (cStat == CONTACT_SENSOR_QUALITY_2)
			{
				appearance->setBarColor(SB_RED);
				appearance->render();
				
				//No more text help at this quality level
			}
			else if (cStat == CONTACT_SENSOR_QUALITY_3)
			{
				appearance->setBarColor(SB_RED);
				appearance->render();
	
				const long resourceID = sensorVehicleClassId( tonnage );
					
				Stuff::Vector4D labelPos = appearance->getEyeScreenPos();
				if ( appearance->canBeSeen() )
					drawSensorTextHelp (labelPos.x, labelPos.y+20.0f, resourceID,SD_RED,false);
			}
			else if (cStat == CONTACT_SENSOR_QUALITY_4)
			{
				appearance->setBarColor(SB_RED);
				appearance->render();
	
				Stuff::Vector4D labelPos = appearance->getEyeScreenPos();
				if ( appearance->canBeSeen() )
				{
					// a type with no name (descID -1) is labelled by its weight, not by string -1
					const long labelID = mc2::sensorContactLabelId( descID, sensorVehicleClassId( tonnage ) );
					drawSensorTextHelp (labelPos.x, labelPos.y+20.0f,labelID,SD_RED,false);
				}
			}
			else if (alphaValue != 0x0)	//What if we are out of LOS and NOT on sensors!!!  Let 'em fade out.
			{
				appearance->setBarColor(SB_RED);
				appearance->render();
			}
		}
		else 
		{
			float barStatus = getTotalEffectiveness();
			
			DWORD color = 0xff7f7f7f;
			if (getTeamId() == Team::home->getId())
			{
				//Two Possibilities.  Either we have the same commander or we don't.
				// If we do, we are on the same "team", if not we are ALLIES!!!
				if (getCommanderId() != Commander::home->getId())
				{
					color = 0x000000ff; 
				}
			}
			else
			{
				color = 0x00ff0000; 
			}
				
			appearance->setBarColor(color);
			appearance->setBarStatus(barStatus);
			appearance->setObjectNameId(descID);
			appearance->render();
			if ( attackRange == FIRERANGE_CURRENT && !isDisabled() )
				appearance->drawIcon( holdFireIconHandle, 5, 5, color );
		}
	}

	if (drawTerrainGrid)
	{
		MovePathPtr path = pilot->getMovePath();
		gosASSERT(path != NULL);
		if (path->numSteps)
		{
			Stuff::Vector4D lineStart, lineEnd;
			for (long i=0;i<path->numSteps;i++)
			{
				if (i != (path->numSteps-1))
				{
					glm::vec3 startPos = path->stepList[i].destination;
					glm::vec3 endPos = path->stepList[i+1].destination;
					startPos.z = land->getTerrainElevation(startPos);
					endPos.z = land->getTerrainElevation(endPos);
					
					eye->projectZ(startPos,lineStart);
					eye->projectZ(endPos,lineEnd);
					
					lineStart.z = lineEnd.z = HUD_DEPTH;
					
					LineElement newElement(lineStart,lineEnd,SD_GREEN,NULL,-1);
					newElement.draw();
				}
			}
		}
	}
	
	
}

//***************************************************************************
void GroundVehicle::Save (PacketFilePtr file, long packetNum)
{
	GroundVehicleData data;
	CopyTo(&data);

	//PacketNum incremented in ObjectManager!!
	file->writePacket(packetNum,(MemoryPtr)&data,sizeof(GroundVehicleData),STORAGE_TYPE_ZLIB);
}

//***************************************************************************
void GroundVehicle::CopyTo (GroundVehicleData *data)
{																	   
	data->accel 				   	 = accel;               
	data->velocityMag 	             = velocityMag;         
														 
	data->suspension                 = suspension;          
	data->movementEnabled            = movementEnabled;     
														 
	data->turretEnabled              = turretEnabled;       
	data->turretRotation 			 = turretRotation;      		
	data->turretBlownThisFrame       = turretBlownThisFrame;
														 
	data->captureable                = captureable;         
	data->deadByCrushed 			 = deadByCrushed;       		
														 
	data->canRefit 					 = canRefit;            	
	data->canRecover                 = canRecover;          
	data->refitting 				 = refitting;           		
	data->recovering                 = recovering;          
	data->mineSweeper                = mineSweeper;         
	data->sweepTime 				 = sweepTime;           		
	data->mineLayer                  = mineLayer;           
	data->aerospaceSpotter           = aerospaceSpotter;    
	data->cellColToMine              = cellColToMine;       
	data->cellRowToMine              = cellRowToMine;       
														 
	data->notMineYet                 = notMineYet;          
														 
	data->battleRating 				 = battleRating;        	
														 
	data->descID 					 = descID;              		
														 
	data->timeInCurrent 			 = timeInCurrent;       		
														 
	data->dVel                       = dVel;                
	data->dRot                       = dRot;                
	data->dAcc                       = dAcc;                
	data->dRVel                      = dRVel;               
	data->dRacc                      = dRacc;               
	data->dTime                      = dTime;               

	data->isVehiclePilot			 = isVehiclePilot;

	if (sensorSystem)
		data->sensorOK					 = !sensorSystem->broken;
	else
		data->sensorOK					 = false;

	Mover::CopyTo(data);
}

//---------------------------------------------------------------------------
void GroundVehicle::Load (GroundVehicleData *data)
{
	Mover::Load(data);

	accel 				   	 = data->accel;               
	velocityMag 	         = data->velocityMag;         
													 
	suspension               = data->suspension;          
	movementEnabled          = data->movementEnabled;     
													 
	turretEnabled            = data->turretEnabled;       
	turretRotation 			 = data->turretRotation;      		
	turretBlownThisFrame     = data->turretBlownThisFrame;
													 
	captureable              = data->captureable;         
	deadByCrushed 			 = data->deadByCrushed;       		
													 
	canRefit 				 = data->canRefit;            	
	canRecover               = data->canRecover;          
	refitting 				 = data->refitting;           		
	recovering               = data->recovering;          
	mineSweeper              = data->mineSweeper;         
	sweepTime 				 = data->sweepTime;           		
	mineLayer                = data->mineLayer;           
	aerospaceSpotter         = data->aerospaceSpotter;    
	cellColToMine            = data->cellColToMine;       
	cellRowToMine            = data->cellRowToMine;       
													 
	notMineYet               = data->notMineYet;          
													 
	battleRating 			 = data->battleRating;        	
													 
	descID 					 = data->descID;              		
	// an id given at run time is another run's count, and an old save has -1: ask by the name
	descID = static_cast<int32_t>( mc2::restoredVehicleNameId( descID, name ) );
													 
	timeInCurrent 			 = data->timeInCurrent;       		
													 
	dVel                     = data->dVel;                
	dRot                     = data->dRot;                
	dAcc                     = data->dAcc;                
	dRVel                    = data->dRVel;               
	dRacc                    = data->dRacc;               
	dTime                    = data->dTime;               

	isVehiclePilot			 = data->isVehiclePilot;

	if (data->sensorOK)
	{
		// null when the sensor pool is used up
		sensorSystem = hasInventoryItem(sensor) ? SensorManager->newSensor() : NULL;
		if (sensorSystem) {
			sensorSystem->setOwner(this);
			sensorSystem->setRange(MasterComponent::masterList[inventory[sensor].masterID].getSensorRange());
			SensorManager->addTeamSensor(teamId, sensorSystem);
		}
	}
}

bool  GroundVehicle::burnRefitPoints (float pointsToBurn)
{
	if (canRefit) 
	{
		armor[GROUNDVEHICLE_LOCATION_TURRET].curArmor -= pointsToBurn;
		if ( armor[GROUNDVEHICLE_LOCATION_TURRET].curArmor <= 0.0f )
		{
			armor[GROUNDVEHICLE_LOCATION_TURRET].curArmor = 0.f;
			if (getCommanderId() == Commander::home->getId())
				soundSystem->playBettySample( BETTY_REPAIR_GONE );
		}
		return(true);
	}
	else
		return(false);
}
