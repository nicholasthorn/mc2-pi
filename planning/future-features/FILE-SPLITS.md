# Splitting the big game files along the remaster's boundaries

Item 13 of `REMASTER-ALIGNMENT.md`. Written 2026-12-14 from a read of
`../mc2-vulkan-remastered` at the pinned snapshot `c5bc87466` against
`pi-port` (`b2de9f5a`), before any code moved.

## What and why

The remaster split five of the game files we share into pieces by
responsibility: `ablmc2`, `controlgui`, `gvehicl`, `group` and `mover`
(their commits `dcf60b87f`, `217255c68`, `bdd46e5a8`, `f0d37de6c`,
`507aa9978`). We split ours along the same lines, under the same file names,
so a fix they make to `gvehicl_weapons.cpp` lands in our `gvehicl_weapons.cpp`.

## Rules

- **Pure moves.** Whole top-level items (a function with the comment banner
  above it, a global, a table) move unchanged. No reformatting, no remaster
  behaviour along with the move: those are separate back-ports.
- **Placement.** Each function goes where the remaster has the function of the
  same name at `c5bc87466`. A function they do not have (ours only, or one
  they deleted as dead code) goes with its neighbour in our file (the piece
  the function above it went to), unless noted below. File-scope globals stay
  in the main file unless the remaster defines them in a piece.
- **Shared names.** Each base gets a `<base>_internal.h` like theirs: the
  main file's include block, the file-scope `extern`s and prototypes, and
  `extern` declarations for the globals defined in one piece and used in
  another. A file-static name that another piece now uses loses its `static`
  (or, for the small ABL helpers that the remaster moved into the header,
  becomes `inline` there). That is the only edit to moved code; each PR lists
  them.
- **Line endings.** The main files keep theirs (CRLF). New pieces and the
  internal headers are LF, as ours rule for new files says and as the
  remaster's index has them, so their patches apply to ours as they are.
  Review with `git diff --color-moved=zebra --color-moved-ws=ignore-space-at-eol`,
  which shows moved lines as moved whatever their line ending.
- **Verification per split.** `scripts/check.sh` on the GL and the GLES build
  dirs, and a deterministic `[STATEHASH]` run
  (`scripts/smoke.sh --deterministic --missions 'mc2_01 mc2_19'`) that must
  match `pi-port` before the split. Each PR also says it was checked that
  every top-level item of the old file appears byte for byte (line endings
  aside) in exactly one new file, and that the new files' lines equal the
  old ones plus only the listed additions (includes, comments, guards,
  `extern`s) and the `static` edits.
- **Order.** Smallest risk first, one PR each: `group`, `gvehicl`,
  `controlgui`, `mover`, `ablmc2`.

## Not taken from the remaster

- Their new code in pieces of their own, which we have no counterpart for:
  `ablmc2_repro.cpp` (repro hooks), `controlgui_hudtabs.cpp` (ImGui HUD tabs),
  `mover_budget_fixture.h`, `mover_los_epoch.h`, `mover_move_type.h`,
  `mover_value_codec.h`. No empty files are made for them.
- Their deletions of dead code (`MoverGroup::handleTacticalOrder`,
  `sortMovers`, `calcFormationGoals`, the `#if 0` speed functions in
  `gvehicl`): ours keep them, placed as below.

## The map

Functions listed in file order; for the pieces of a class, the class name is
left off its own methods.

### group (1226 lines)

- **`group.cpp`** (287 lines, 15 functions): `destroy`, `add`, `remove`, `isMember`, `disband`, `setPoint`, `getPoint`, `getMover`, `selectPoint`, `getMovers`, `getPointPilot`, `statusCount`, `addToGUI`, `copyTo`, `init`
- **`group_goals.cpp`** (546 lines, 6 functions): `inMapBounds`, `sortMovers`, `calcFormationGoals`, `calcMoveGoals`, `calcJumpGoals`, `calcJumpGoals`
  - not matched in the remaster, placed here: `MoverGroup::sortMovers`, `MoverGroup::calcFormationGoals`
- **`group_orders.cpp`** (393 lines, 16 functions): `handleTacticalOrder`, `orderMoveToPoint`, `orderMoveToObject`, `orderTraversePath`, `orderPatrolPath`, `orderPowerDown`, `orderPowerUp`, `orderAttackObject`, `orderWithdraw`, `orderEject`, `triggerAlarm`, `handleMateCrippled`, `handleMateDisabled`, `handleMateDestroyed`, `handleMateEjected`, `handleMateFiredWeapon`
  - not matched in the remaster, placed here: `MoverGroup::handleTacticalOrder`

`handleTacticalOrder` goes to `group_orders.cpp` rather than its neighbour
`group_goals.cpp`: it is order handling.

### gvehicl (5524 lines)

- **`gvehicl.cpp`** (1489 lines, 17 functions): `GroundVehicleType::init`, `GroundVehicleType::destroy`, `GroundVehicleType::init`, `GroundVehicleType::handleCollision`, `GroundVehicleType::handleDestruction`, `GroundVehicleType::loadHotSpots`, `GroundVehicleType::createInstance`, `loadGameSystem`, `handleStaticCollision`, `init`, `setControl`, `init`, `calcCV`, `pilotingCheck`, `destroy`, `mineCheck`, `setTeamId`
- **`gvehicl_control.cpp`** (528 lines, 9 functions): `getPositionFromHS`, `disable`, `getStatusRating`, `createVehiclePilot`, `updateAIControl`, `updateNetworkControl`, `updatePlayerControl`, `updateDynamics`, `updateAnimations`
- **`gvehicl_move.cpp`** (1208 lines, 13 functions): `pivotTo`, `calcThrottleLimits`, `getSpeedState`, `updateMoveStateGoal`, `updateMovePath`, `setNextMovePath`, `setControlSettings`, `updateTurret`, `updateMovement`, `netUpdateMovePath`, `netUpdateMovement`, `crashAvoidanceSystem`, `calcMaxSpeed`
  - not matched in the remaster, placed here: `GroundVehicle::calcMaxSpeed`
- **`gvehicl_update.cpp`** (993 lines, 7 functions): `update`, `renderShadows`, `render`, `Save`, `CopyTo`, `Load`, `burnRefitPoints`
  - not matched in the remaster, placed here: `GroundVehicle::render`
- **`gvehicl_weapons.cpp`** (1306 lines, 15 functions): `relFacingTo`, `calcAttackChance`, `calcHitLocation`, `hitInventoryItem`, `destroyBodyLocation`, `injureBodyLocation`, `buildStatusChunk`, `handleStatusChunk`, `buildMoveChunk`, `handleMoveChunk`, `weaponLocked`, `handleWeaponHit`, `fireWeapon`, `handleWeaponFire`, `getTotalEffectiveness`

`calcMaxSpeed` stands for the four `#if 0` speed functions
(`calcMaxSpeed`, `calcSlowSpeed`, `calcModerateSpeed`, `calcSpriteSpeed`),
moved as one block to `gvehicl_move.cpp`. `render` is the remaster's
`renderView`, which sits in `gvehicl_update.cpp` beside `renderShadows`.

### controlgui (3901 lines)

- **`controlgui.cpp`** (748 lines, 34 functions): `mc2xSelected`, `mc2xSelection`, `ControlGui`, `~ControlGui`, `pushButton`, `flashRPTotal`, `animateTacMap`, `isOverTacMap`, `inRegion`, `addMover`, `removeMover`, `initMechs`, `getRun`, `toggleJump`, `getJump`, `toggleDefaultSpeed`, `setDefaultSpeed`, `isDefaultSpeed`, `getWalk`, `toggleGuard`, `getGuard`, `setRange`, `getCurrentRange`, `ControlButton::render`, `ControlButton::press`, `ControlButton::makeAmbiguous`, `ControlButton::disable`, `ControlButton::hide`, `ControlButton::isEnabled`, `ControlButton::move`, `getButton`, `ControlButton::makeUVs`, `ControlButton::toggle`, `ControlButton::setColor`
  - not matched in the remaster, placed here: `mc2xSelected`, `mc2xSelection`
- **`controlgui_chat.cpp`** (436 lines, 18 functions): `beginPause`, `endPause`, `switchTabs`, `playMovie`, `resultsDone`, `setRolloverHelpText`, `toggleHoldPosition`, `updateChat`, `toggleChat`, `eatChatKey`, `setChatText`, `setForceGroupText`, `renderChatText`, `isMoviePlaying`, `playPilotVideo`, `endPilotVideo`, `cancelInfo`, `showServerMissing`
  - not matched in the remaster, placed here: `ControlGui::setForceGroupText`
- **`controlgui_init.cpp`** (561 lines, 4 functions): `ControlButton::initButtons`, `initStatics`, `initRects`, `swapResolutions`
- **`controlgui_objectives.cpp`** (471 lines, 4 functions): `renderResults`, `RenderObjectives`, `renderPlayerStatus`, `renderObjective`
- **`controlgui_render.cpp`** (180 lines, 1 functions): `render`
- **`controlgui_update.cpp`** (490 lines, 4 functions): `update`, `handleClick`, `doStop`, `toggleFireFromCurrentPos`
- **`controlgui_vehicle.cpp`** (1015 lines, 35 functions): `updateVehicleTab`, `renderVehicleTab`, `handleVehicleClick`, `unPressAllVehicleButtons`, `disableAllVehicleButtons`, `getVehicleName`, `supportCost`, `strikeCost`, `getVehicleNameFromID`, `getMines`, `getSalvage`, `getRepair`, `getGuardTower`, `renderHelpText`, `renderInfoTab`, `isSelectingInfoObject`, `setInfoWndMover`, `setVehicleCommand`, `getVehicleCommand`, `shownButtonAt`, `leftClicked`, `releaseButtonSet`, `loadButtonSet`, `loadButtonSet`, `initFormationButtons`, `updateFormationButtons`, `getVehicleCount`, `stockVehicleShown`, `initMC2XSupport`, `updateMC2XSupport`, `initMC2XCommands`, `updateMC2XCommands`, `handleMC2XUnitCommand`, `endPickUp`, `renderMC2XSupport`
  - not matched in the remaster, placed here: `ControlGui::supportCost`, `ControlGui::strikeCost`, `shownButtonAt`, `leftClicked`, `releaseButtonSet`, `loadButtonSet`, `loadButtonSet`, `ControlGui::initFormationButtons`, `ControlGui::updateFormationButtons`, `ControlGui::getVehicleCount`, `ControlGui::stockVehicleShown`, `ControlGui::initMC2XSupport`, `ControlGui::updateMC2XSupport`, `ControlGui::initMC2XCommands`, `ControlGui::updateMC2XCommands`, `ControlGui::handleMC2XUnitCommand`, `ControlGui::endPickUp`, `ControlGui::renderMC2XSupport`

Our MC2X and formation block (from `shownButtonAt` to `renderMC2XSupport`,
480 lines, MC2X support vehicles, MC2X unit commands, formation buttons and
the button-set helpers they share) moves as one block to
`controlgui_vehicle.cpp`, beside the support-vehicle tab it extends. The
remaster has no `controlgui_hudtabs.cpp` counterpart in ours.

### mover (7593 lines)

- **`mover.cpp`** (982 lines, 24 functions): `setPartId`, `setTeamId`, `getTeam`, `getCommander`, `isFriendly`, `isEnemy`, `isNeutral`, `setGroupId`, `getGroup`, `setPosition`, `rotate`, `rotate`, `setAwake`, `relFacingDelta`, `relFacingTo`, `getTerrainAngle`, `getVelocityTilt`, `getFireArc`, `destroy`, `relativePosition`, `setSensorRange`, `hasActiveProbe`, `getEcmRange`, `hasNullSignature`
- **`mover_attack.cpp`** (704 lines, 10 functions): `calcAttackChance`, `ammoExplosion`, `disable`, `shutDown`, `startUp`, `tradeRefresh`, `isWithdrawing`, `refit`, `calcRecoverPrice`, `recover`
- **`mover_chunks.cpp`** (957 lines, 21 functions): `getMoverFromHandle`, `getAdjCell`, `cellDirToCell`, `MoveChunk::build`, `MoveChunk::build`, `MoveChunk::pack`, `MoveChunk::unpack`, `MoveChunk::equalTo`, `setMoveChunk`, `StatusChunk::build`, `StatusChunk::pack`, `StatusChunk::unpack`, `StatusChunk::equalTo`, `MoverDynamics::init`, `MoverDynamics::init`, `MoverDynamics::init`, `MoverDynamics::init`, `MoverControl::reset`, `MoverControl::brake`, `MoverControl::update`, `MoverControl::init`
- **`mover_combat.cpp`** (1433 lines, 64 functions): `handleTacticalOrder`, `reduceAntiMissileAmmo`, `pilotingCheck`, `updateDamageTakenRate`, `setPilotHandle`, `loadPilot`, `setCommanderId`, `getPoint`, `hasWeaponNode`, `getLOSPosition`, `clearWeaponFireChunks`, `addWeaponFireChunk`, `addWeaponFireChunks`, `grabWeaponFireChunks`, `updateWeaponFireChunks`, `clearCriticalHitChunks`, `addCriticalHitChunk`, `addCriticalHitChunks`, `grabCriticalHitChunks`, `updateCriticalHitChunks`, `clearRadioChunks`, `addRadioChunk`, `addRadioChunks`, `grabRadioChunks`, `updateRadioChunks`, `playMessage`, `setThreatRating`, `getThreatRating`, `enemyRevealed`, `getDamageClass`, `setTeleportPosition`, `getInventoryDamage`, `getVisualRange`, `setChallenger`, `getChallenger`, `getContacts`, `getContactStatus`, `weaponLocked`, `weaponInRange`, `getWeaponsReady`, `getWeaponsLocked`, `getWeaponsInRange`, `getWeaponShots`, `getWeaponIndirectFire`, `getWeaponAreaEffect`, `getWeaponAmmoLevel`, `getWeaponIsEnergy`, `calcWeaponEffectiveness`, `calcAmmoTotals`, `calcFireRanges`, `getOrderedFireRange`, `getMinFireRange`, `getMaxFireRange`, `getOptimalFireRange`, `isWeaponIndex`, `isWeaponMissile`, `isWeaponReady`, `startWeaponRecycle`, `tallyAmmo`, `needsRefit`, `reduceAmmo`, `deductWeaponShot`, `sortWeapons`, `hasNonAreaWeapon`
  - not matched in the remaster, placed here: `Mover::getDamageClass`
- **`mover_diag.cpp`** (737 lines, 5 functions): `DebugMoveChunk`, `DebugStatusChunk`, `updateDebugWindow`, `printFireWeaponDebugInfo`, `printHandleWeaponHitDebugInfo`
- **`mover_init.cpp`** (641 lines, 4 functions): `loadGameSystem`, `set`, `init`, `release`
  - not matched in the remaster, placed here: `Mover::set`
- **`mover_misc.cpp`** (638 lines, 18 functions): `drawSensorTextHelp`, `drawWaypointPath`, `updateDrawWaypointPath`, `initOptimalCells`, `GetBlockedDoorCells`, `PlaceMovers`, `PlaceStationaryMovers`, `isCloseToFirstTacOrder`, `removeFromUnitGroup`, `addToUnitGroup`, `isInUnitGroup`, `handleEjection`, `isWeaponWorking`, `Save`, `CopyTo`, `restoreVtable`, `restoreLoadedVtables`, `Load`
  - not matched in the remaster, placed here: `restoreVtable`, `restoreLoadedVtables`
- **`mover_path.cpp`** (1501 lines, 20 functions): `calcOffsetMoveGoal`, `insertMoveGoal`, `inMapBounds`, `calcBestGoalFromTarget`, `calcLineOfSightView`, `setMoveType`, `calcGlobalPath`, `canMoveHere`, `calcMoveGoal`, `calcMovePath`, `calcEscapePath`, `getAdjacentCellPathLocked`, `getPathRangeLock`, `setPathRangeLock`, `releasePathLocks`, `updatePathLock`, `getPathRangeBlocked`, `updateHustleTime`, `bounceToAdjCell`, `calcMovePath`
  - not matched in the remaster, placed here: `Mover::calcLineOfSightView`, `Mover::releasePathLocks`

### ablmc2 (8064 lines)

- **`ablmc2.cpp`** (713 lines, 23 functions): `ablMallocCallback`, `ablFreeCallback`, `ablFileCreateCB`, `ablFileOpenCB`, `ablFileCloseCB`, `ablFileEofCB`, `ablFileReadCB`, `ablFileReadIntCB`, `ablFileReadLongCB`, `ablFileReadStringCB`, `ablFileReadLineExCB`, `ablFileWriteCB`, `ablFileWriteByteCB`, `ablFileWriteIntCB`, `ablFileWriteLongCB`, `ablFileWriteStringCB`, `ablDebuggerPrintCallback`, `ablDebugPrintCallback`, `ablSeedRandom`, `ablFatalCallback`, `ablEndlessStateCallback`, `initABL`, `closeABL`
  - not matched in the remaster, placed here: `ablMallocCallback`, `ablFreeCallback`
- **`ablmc2_camera.cpp`** (1098 lines, 43 functions): `getMoversWithinRadius`, `calcAttackPlan`, `calcBestTarget`, `execSetMovieMode`, `execEndMovieMode`, `execGetGeneralAlarm`, `execSetGeneralAlarm`, `execFadeToColor`, `execForceMovieEnd`, `execGetCameraPosition`, `execSetCameraPosition`, `execSetCameraGoalPosition`, `execGetCameraGoalPosition`, `execGetCameraRotation`, `execSetCameraRotation`, `execSetCameraGoalRotation`, `execGetCameraGoalRotation`, `execGetCameraZoom`, `execSetCameraZoom`, `execGetCameraGoalZoom`, `execSetCameraGoalZoom`, `execSetCameraVelocity`, `execGetCameraVelocity`, `execSetCameraGoalVelocity`, `execGetCameraGoalVelocity`, `execSetCameraLookObject`, `execGetCameraLookObject`, `execGetCameraFrameLength`, `execAnimationCallout`, `execTutorialText`, `execGUIIsAOEStyle`, `execSetInvulnerable`, `execFreezeGUI`, `execLogisticsScreenId`, `execLogisticsAnimationCallout`, `execLogisticsInCallout`, `execInCallout`, `execIsPlayingVoiceOver`, `execStopVoiceOver`, `execGetLogisticsTime`, `execRequestHelp`, `execRequestTarget`, `execRequestShelter`
- **`ablmc2_internal.h`** (104 lines, 8 functions): `teamFromObjectId`, `double2long`, `isObjectId`, `isUnitId`, `isTeamId`, `getObject`, `getWarrior`, `getMovers`
  - not matched in the remaster, placed here: `teamFromObjectId`, `double2long`, `isObjectId`, `isUnitId`, `isTeamId`, `decl getObject`, `getObject`, `getWarrior`, `decl getMovers`, `getMovers`
- **`ablmc2_misc.cpp`** (655 lines, 21 functions): `execIsGateOpen`, `execGetUnitStatus`, `execRepair`, `execGetFixed`, `execGetRepairState`, `execIsTeamTargeting`, `execIsTeamCapturing`, `execSendMessage`, `execGetMessage`, `execGetHomeTeam`, `execIsServer`, `execCalcPartID`, `execSetDebugString`, `execBreak`, `execPathExists`, `execConvertCoords`, `execSetPilotState`, `execGetPilotState`, `execGetNextPilotEvent`, `execSetTargetPriority`, `execSetDebugWindow`
- **`ablmc2_objects.cpp`** (923 lines, 41 functions): `execDamageObject`, `execSetAttackRadius`, `execObjectChangeSides`, `execDistanceToObject`, `execDistanceToPosition`, `execObjectSuicide`, `execSetObjectHidden`, `execObjectCreate`, `execObjectExists`, `execObjectStatus`, `execObjectStatusCount`, `execObjectVisible`, `execObjectTeam`, `execObjectCommander`, `execObjectClass`, `execSetTimer`, `execCheckTimer`, `execEndTimer`, `execSetObjectiveTimer`, `execCheckObjectiveTimer`, `execSetObjectiveStatus`, `execCheckObjectiveStatus`, `execSetObjectiveType`, `execCheckObjectiveType`, `execPlayDigitalMusic`, `execStopMusic`, `execPlaySoundEffect`, `execPlayVideo`, `execSetRadio`, `execPlaySpeech`, `execPlayBetty`, `execGetMissionWon`, `execGetMissionLost`, `execGetObjectiveSuccess`, `execGetObjectiveFailed`, `execGetEnemyDestroyed`, `execGetFriendlyDestroyed`, `execPlayerInCombat`, `execGetSensorsActive`, `execGetCurrentMusicId`, `execGetMissionTuneId`
  - not matched in the remaster, placed here: `execSetObjectHidden`
- **`ablmc2_orders.cpp`** (659 lines, 19 functions): `execGetObjects`, `execOrderWait`, `execOrderMoveTo`, `execOrderMoveToObject`, `execOrderMoveToContact`, `execOrderPowerDown`, `execOrderPowerUp`, `execOrderAttackObject`, `execOrderAttackContact`, `execOrderWithdraw`, `execObjectInWithdrawal`, `execCoreMoveTo`, `execCoreMoveToObject`, `execCorePower`, `execCoreAttack`, `execCoreCapture`, `execCoreScan`, `execCoreControl`, `execCoreEject`
- **`ablmc2_position.cpp`** (89 lines, 2 functions): `execGetRelativePositionToPoint`, `execGetRelativePositionToObject`
- **`ablmc2_queries.cpp`** (1040 lines, 39 functions): `execGetId`, `execGetTime`, `execGetTimeLeft`, `execSelectObject`, `execSelectWarrior`, `execGetWarriorStatus`, `execGetContacts`, `execGetEnemyCount`, `execSelectContact`, `execIsContact`, `execGetContactId`, `execGetContactStatus`, `execGetContactRelativePosition`, `execSetTarget`, `execGetTarget`, `execGetWeaponsReady`, `execGetWeaponsLocked`, `execGetWeaponsInRange`, `execGetWeaponShots`, `execGetWeaponRanges`, `execGetObjectPosition`, `execGetIntegerMemory`, `execGetRealMemory`, `execGetAlarmTriggers`, `execGetChallenger`, `execGetTimeWithoutOrders`, `execGetFireRanges`, `execGetAttackers`, `execGetAttackerInfo`, `execSetChallenger`, `execSetIntegerMemory`, `execSetRealMemory`, `execHasMoveGoal`, `execHasMovePath`, `execSortWeapons`, `execGetVisualRange`, `execGetUnitMates`, `execGetTacOrder`, `execGetLastTacOrder`
- **`ablmc2_roster.cpp`** (1287 lines, 63 functions): `execTDebugString`, `execMCPrint`, `execGetMissionStatus`, `execAddTriggerArea`, `execIsTriggerAreaHit`, `execResetTriggerArea`, `execRemoveTriggerArea`, `execGetWeapons`, `execGetWeaponsStatus`, `execSetMoveArea`, `execClearTacOrder`, `execPlayWave`, `execSetWillHelp`, `execGetLastScan`, `execGetMapInfo`, `execIsOffMap`, `execSetGoalPlanning`, `execSetEject`, `execSetKeepMoving`, `countEnemiesWithin`, `execGetTargetRelativePosition`, `execGetRelativePositionToTarget`, `execNewDistanceToPosition`, `execNumEnemiesWithinRadius`, `execNeedsRefit`, `execIsRefit`, `execIsSelected`, `execHasOrderFromPlayer`, `execScanAreaCapture`, `execScanAreaRepair`, `execNewPower`, `execTeleportToPoint`, `execSetPartId`, `execSetUnitForceGroup`, `execGetCampaignGlobalVar`, `execSetCampaignGlobalVar`, `execToggleRepairTruck`, `execToggleArtilleryPiece`, `execToggleDeployer`, `execSetDeployerEnabled`, `execAutoScan`, `execAutoMedicalWithinRadius`, `execAutoRepairWithinRadius`, `queueBrain`, `applyNewPilot`, `ablClearQueuedBrains`, `ablApplyQueuedBrains`, `moveMoverToForce`, `execAddMoverToPlayer`, `execRemoveMoverFromPlayer`, `execSetBrain`, `execSetTextMsg`, `execHirePilot`, `execAddNewPilotToPlayer`, `execAddResourcePoints`, `execAddMoney`, `execSetSalvageCraftEnabled`, `execToggleSalvageCraft`, `execSetTxtBuildingName`, `execSetFixedBuildingRP`, `execDamageMechArmor`, `execDestroyMechBodyLocation`, `execSetMechGesture`
  - not matched in the remaster, placed here: `countEnemiesWithin`, `execNewPower`, `execToggleDeployer`, `execSetDeployerEnabled`, `type QueuedBrain`, `var QueuedBrains`, `queueBrain`, `applyNewPilot`, `ablClearQueuedBrains`, `ablApplyQueuedBrains`, `moveMoverToForce`, `execSetBrain`, `execSetFixedBuildingRP`
- **`ablmc2_state.cpp`** (1496 lines, 48 functions): `execSetObjectActive`, `execObjectTypeID`, `execGetTerrainObjectPartID`, `execGetWeaponAmmo`, `execInArea`, `execObjectRemove`, `execCreateInfantry`, `execGetSensorsWorking`, `execGetCurrentBRValue`, `execSetCurrentBRValue`, `execGetArmorPts`, `execGetMaxArmor`, `execGetPilotID`, `execGetPilotWounds`, `execSetPilotWounds`, `execGetObjectActive`, `execGetObjectDamage`, `execGetObjectDmgPts`, `execGetObjectMaxDmg`, `execSetObjectDamage`, `execGetGlobalValue`, `execSetGlobalValue`, `execSetObjectivePos`, `execSetSensorRange`, `execSetTonnage`, `execSetExplosionDamage`, `execSetExplosionRadius`, `execSetSalvage`, `execSetSalvageStatus`, `execSetAnimation`, `execSetRevealed`, `execGetSalvage`, `execOrderRefit`, `execSetCaptured`, `execOrderCapture`, `execSetCapturable`, `execIsCaptured`, `execIsCapturable`, `execWasEverCapturable`, `execSetBuildingName`, `execCallStrike`, `execCallStrikeEx`, `execOrderLoadElementals`, `execOrderDeployElementals`, `execAddPrisoner`, `execLockGateOpen`, `execLockGateClosed`, `execReleaseGateLock`

The small id helpers (`double2long` to `getMovers`) and `teamFromObjectId`
go to `ablmc2_internal.h`, where the remaster has them as `inline`
functions; `teamFromObjectId` changes from `static` to `inline`.
`countEnemiesWithin` goes to `ablmc2_roster.cpp` with the three functions
that call it. `ablMallocCallback` and `ablFreeCallback` stay in `ablmc2.cpp`
with the other host callbacks and `initABL`, as in the remaster.

## Status

| File | PR | State |
|---|---|---|
| group | #272 | split: `[STATEHASH]` unchanged on desktop GL and GLES (mc2_01 `b0a33e94`, mc2_19 `90af67a0`) |
| gvehicl | #273 | split: `[STATEHASH]` unchanged on desktop GL and GLES; ratchet baseline rewritten for the moved Win32 sites |
| controlgui | #275 | split: `[STATEHASH]` unchanged on desktop GL and GLES |
| mover | #276 | split: `[STATEHASH]` unchanged on desktop GL and GLES |
| ablmc2 | (stacked on #276) | split: `[STATEHASH]` unchanged on desktop GL and GLES; the `best_target` test slice follows `calcBestTarget` |
