// MoverGroup: the goal-cell search (move, jump and formation goals).
// Declared in the class headers; shared names in group_internal.h.
#include "group_internal.h"

//---------------------------------------------------------------------------

inline bool inMapBounds (long r, long c, long mapHeight, long mapWidth) {

	return((r >= 0) && (r < mapHeight) && (c >= 0) && (c < mapWidth));
}

//---------------------------------------------------------------------------

#define	JUMPMAP_TILE_DIM	3
#define	JUMPMAP_CELL_DIM	MAPCELL_DIM * JUMPMAP_TILE_DIM

char CellSpiralIncrement[JUMPMAP_CELL_DIM * JUMPMAP_CELL_DIM * 2] = {
	-1, 0,
	0, 1,
	1, 0,
	1, 0,
	0, -1,
	0, -1,
	-1, 0,
	-1, 0,

	-1, 0,
	0, 1,
	0, 1,
	0, 1,
	1, 0,
	1, 0,
	1, 0,
	1, 0,
	0, -1,
	0, -1,
	0, -1,
	0, -1,
	-1, 0,
	-1, 0,
	-1, 0,
	-1, 0,

	-1, 0,
	0, 1,
	0, 1,
	0, 1,
	0, 1,
	0, 1,
	1, 0,
	1, 0,
	1, 0,
	1, 0,
	1, 0,
	1, 0,
	0, -1,
	0, -1,
	0, -1,
	0, -1,
	0, -1,
	0, -1,
	-1, 0,
	-1, 0,
	-1, 0,
	-1, 0,
	-1, 0,
	-1, 0,

	-1, 0,
	0, 1,
	0, 1,
	0, 1,
	0, 1,
	0, 1,
	0, 1,
	0, 1,
	1, 0,
	1, 0,
	1, 0,
	1, 0,
	1, 0,
	1, 0,
	1, 0,
	1, 0,
	0, -1,
	0, -1,
	0, -1,
	0, -1,
	0, -1,
	0, -1,
	0, -1,
	0, -1,
	-1, 0,
	-1, 0,
	-1, 0,
	-1, 0,
	-1, 0,
	-1, 0,
	-1, 0,
	-1, 0
};

//---------------------------------------------------------------------------

void MoverGroup::sortMovers (long numMoversInGroup, MoverPtr* moverList, Stuff::Vector3D destination) {

	Mover::sortList->clear();
	for (long i = 0; i < numMoversInGroup; i++) {
		long index = -1;
		float dist = (float)3.48E+37;
		if (moverList[i]) {
			index = i;
			Stuff::Vector3D resultVector;
			resultVector.Subtract(moverList[i]->getPosition(), destination);
			dist = resultVector.GetLength();
		}
		Mover::sortList->setId(i, index);
		Mover::sortList->setValue(i, dist);
	}
	Mover::sortList->sort(false);
	for (int i = 0; i < numMoversInGroup; i++) {
		long moverIndex = Mover::sortList->getId(i);
		if (moverIndex != -1)
			moverList[moverIndex]->selectionIndex = i;
	}
}

//---------------------------------------------------------------------------

#define	GOALMAP_DIM	61

//---------------------------------------------------------------------------
// wolfman-MC2X's move formations (formation.h). goalList holds the stock
// goals (calcMoveGoals) for movers[0..numMovers); each mover gets the slot of
// the shape nearest it instead, on a free cell walkable from the stock goals,
// or keeps its stock goal when there is none near its slot. Returns how many
// movers got a slot. kKeepShape: the shape the group already stands in.

long MoverGroup::calcFormationGoals (long kind, Stuff::Vector3D goal, long numMovers, MoverPtr* movers, Stuff::Vector3D* goalList) {

	const bool keepShape = (kind == formation::kKeepShape);
	if ((numMovers < 2) || (numMovers > MAX_MOVERS) || (!keepShape && ((kind <= formation::kNone) || (kind >= formation::kCount))))
		return(0);

	formation::Point moverPos[MAX_MOVERS];
	formation::Point slotPos[MAX_MOVERS];
	int slotOf[MAX_MOVERS];
	formation::Point centre = {0.0f, 0.0f};
	for (long i = 0; i < numMovers; i++) {
		Stuff::Vector3D pos = movers[i]->getPosition();
		moverPos[i].x = pos.x;
		moverPos[i].y = pos.y;
		centre.x += pos.x;
		centre.y += pos.y;
	}
	centre.x /= (float)numMovers;
	centre.y /= (float)numMovers;

	// three cells apart, facing from the group to the goal
	const float spacing = 3.0f * Terrain::worldUnitsPerCell;
	const formation::Point target = {goal.x, goal.y};
	const formation::Point heading = {goal.x - centre.x, goal.y - centre.y};
	if (keepShape) {
		// each unit's own place, drawn in to 20 cells from the centre at most
		formation::keepShape(moverPos, numMovers, target, 20.0f * Terrain::worldUnitsPerCell, slotPos);
		for (long i = 0; i < numMovers; i++)
			slotOf[i] = i;
	}
	else {
		formation::place((formation::Kind)kind, numMovers, target, heading, spacing, slotPos);
		formation::assign(moverPos, slotPos, numMovers, slotOf);
	}

	// walkable from the first stock goal (a passable cell the goal reaches),
	// within the shape's size plus a few cells
	float extent = 0.0f;
	for (long i = 0; i < numMovers; i++) {
		float d = (float)sqrt((slotPos[i].x - goal.x) * (slotPos[i].x - goal.x) + (slotPos[i].y - goal.y) * (slotPos[i].y - goal.y));
		if (d > extent)
			extent = d;
	}
	long radius = (long)(extent / Terrain::worldUnitsPerCell) + 6;
	if (radius > 80)
		radius = 80;
	int refRow, refCol;
	land->worldToCell(goalList[0], refRow, refCol);
	auto passable = [](int row, int col) {
		return inMapBounds(row, col, GameMap->height, GameMap->width) && GameMap->getPassable(row, col);
	};
	const formation::Reach reach(refRow, refCol, (int)radius, passable);

	int takenRow[MAX_MOVERS];
	int takenCol[MAX_MOVERS];
	long numTaken = 0;
	auto isFree = [&](int row, int col) {
		if (!reach.contains(row, col))
			return false;
		for (long t = 0; t < numTaken; t++)
			if ((takenRow[t] == row) && (takenCol[t] == col))
				return false;
		return true;
	};

	long placed = 0;
	for (long i = 0; i < numMovers; i++) {
		Stuff::Vector3D slot(slotPos[slotOf[i]].x, slotPos[slotOf[i]].y, 0.0f);
		int row, col;
		land->worldToCell(slot, row, col);
		bool found = formation::nearestFreeCell(row, col, 3, isFree);
		if (found)
			placed++;
		else {
			// no free cell near its slot: the free cell nearest its stock goal,
			// which another unit may already have been given
			land->worldToCell(goalList[i], row, col);
			found = formation::nearestFreeCell(row, col, 6, isFree);
		}
		if (found) {
			takenRow[numTaken] = row;
			takenCol[numTaken] = col;
			numTaken++;
			land->cellToWorld(row, col, goalList[i]);
		}
	}
	return(placed);
}

//---------------------------------------------------------------------------

long MoverGroup::calcMoveGoals (Stuff::Vector3D goal, long numMovers, Stuff::Vector3D* goalList) {

	if ( !numMovers ) // 07/24/HKG: crashes if no movers
		return 0;

	if (!goalMap) {
		goalMap = (GoalMapNode*)malloc(sizeof(GoalMapNode) * GOALMAP_DIM * GOALMAP_DIM);
		if (!goalMap)
			Fatal(0, " MoverGroup.calcMoveGoals: unable to malloc goalMap ");
	}

	int goalRow, goalCol;
	land->worldToCell(goal, goalRow, goalCol);
	int topLeftRow = goalRow - GOALMAP_DIM / 2;
	int topLeftCol = goalCol - GOALMAP_DIM / 2;

	//-----------------------------------------------------------------
	// A goal cell must have a route to it from the clicked cell's area,
	// as the home team moves (its gates open, others' closed). Asked only of
	// a cell about to be given out, once per area: the search stops at
	// numMovers goals, so most of the window is never asked about. Cached
	// per order, not in GlobalMap's pathExistsTable, which does not know the
	// team.
	GlobalMapPtr globalMap = GlobalMoveMap[0];
	long clickArea = inMapBounds(goalRow, goalCol, GameMap->height, GameMap->width) ? globalMap->calcArea(goalRow, goalCol) : -1;
	GroupGoalAreas askedAreas;
	auto canReach = [globalMap, clickArea] (long area) {
		GlobalPathStep path[MAX_GLOBAL_PATH];
		char oldTeamID = globalMap->moverTeamID;
		globalMap->moverTeamID = Team::home ? (char)Team::home->getId() : -1;
		long numSteps = globalMap->calcPath(clickArea, area, path);
		globalMap->moverTeamID = oldTeamID;
		return (numSteps > 0);
	};
	for (int r = 0; r < GOALMAP_DIM; r++)
		for (int c = 0; c < GOALMAP_DIM; c++) {
			int index = r * GOALMAP_DIM + c;
			if (!inMapBounds(topLeftRow + r, topLeftCol + c, GameMap->height, GameMap->width)) {
				// off the map: blocked, not whatever the last order left here
				goalMap[index].cost = COST_BLOCKED;
				goalMap[index].flags = 0;
				goalMap[index].g = 0;
				continue;
			}
			goalMap[index].cost = GameMap->getPassable(topLeftRow + r, topLeftCol + c) ? 100 : COST_BLOCKED;
			goalMap[index].flags = GOALFLAG_AVAILABLE + GOALFLAG_NO_NEIGHBORS;
			goalMap[index].g = 0;
		}

	//-----------------------------------------------------------------
	// If we haven't already, create the OPEN list. The goal search has its
	// own: calcPath, asked during the search, clears and fills the shared one.
	if (!goalOpenList) {
		goalOpenList = new PriorityQueue;
		gosASSERT(goalOpenList != NULL);
		goalOpenList->init(GOALMAP_DIM * GOALMAP_DIM);
	}

	int curRow = GOALMAP_DIM / 2;
	int curCol = GOALMAP_DIM / 2;
	
	GoalMapNode* curMapNode = &goalMap[curRow * GOALMAP_DIM + curCol];

	//-----------------------------------------------------------------
	// Put the START (the goal, in this case) on the empty OPEN list...
	PQNode initialVertex;
	initialVertex.key = curMapNode->g;
	initialVertex.id = curRow * GOALMAP_DIM + curCol;
	initialVertex.row = curRow;
	initialVertex.col = curCol;
	goalOpenList->clear();
	goalOpenList->insert(initialVertex);
	curMapNode->setFlag(GOALFLAG_OPEN);

	long numGoalsFound = 0;
	while (!goalOpenList->isEmpty()) {

		//----------------------
		// Grab the best node...
		PQNode bestPQNode;
		goalOpenList->remove(bestPQNode);
		curRow = bestPQNode.row;
		curCol = bestPQNode.col;
		GoalMapNode* bestMapNode = &goalMap[curRow * GOALMAP_DIM + curCol];
		bestMapNode->clearFlag(GOALFLAG_OPEN);

		//----------------------------
		// Now, close the best node...
		bestMapNode->setFlag(GOALFLAG_CLOSED);

		bool markNeighbors = false;
		//------------------------------
		// Have we found a valid goal...
		if (bestMapNode->cost < COST_BLOCKED)
			if (bestMapNode->flags & GOALFLAG_NO_NEIGHBORS)
				if (bestMapNode->flags & GOALFLAG_AVAILABLE) {
					bestMapNode->clearFlag(GOALFLAG_AVAILABLE);
					// a cell no route reaches is searched through but never a goal
					if (groupGoalAreaUsable(globalMap->calcArea(topLeftRow + curRow, topLeftCol + curCol), clickArea, askedAreas, canReach)) {
						land->cellToWorld(topLeftRow + curRow, topLeftCol + curCol, goalList[numGoalsFound++]);
						markNeighbors = true;
					}
				}
		if (numGoalsFound == numMovers)
			break;

		if (markNeighbors) {
			static long cellShift[8][2] = {{-1, 0}, {-1, 1}, {0, 1}, {1, 1}, {1, 0}, {1, -1}, {0, -1}, {-1, -1}};
			for (long i = 0; i < 8; i++) {
				long nRow = curRow + cellShift[i][0];
				// curCol: the shipped game used curRow here, so goals ended up
				// side by side (planning/PROGRESS.md)
				long nCol = curCol + cellShift[i][1];
				if (inMapBounds(nRow, nCol, GOALMAP_DIM, GOALMAP_DIM))
					goalMap[nRow * GOALMAP_DIM + nCol].clearFlag(GOALFLAG_NO_NEIGHBORS);
			}
		}

		long bestNodeG = bestMapNode->g;
		for (long dir = 0; dir < 4; dir++) {
			//------------------------------------------------------------
			// First, make sure this is a legit direction to go. We do NOT
			// move diagonally, when checking these cells...
			//------------------------------------------------------------
			// Now, process this direction. First, calc the cell to check,
			// offset from the current cell...
			static long cellShift[4][2] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};
			long succRow = curRow + cellShift[dir][0];
			long succCol = curCol + cellShift[dir][1];
			//--------------------------------
			// If it's on the map, check it...
			if (inMapBounds(succRow, succCol, GOALMAP_DIM, GOALMAP_DIM)) {
				GoalMapNode* succMapNode = &goalMap[succRow * GOALMAP_DIM + succCol];
				if (succMapNode->cost < COST_BLOCKED) {
					long succNodeG = bestNodeG + succMapNode->cost;
					if ((succMapNode->flags & (GOALFLAG_OPEN + GOALFLAG_CLOSED)) == 0) {
						//-------------------------------------------------
						// This node is neither OPEN nor CLOSED, so toss it
						// into the OPEN list...
						//succMapNode->parent = dirToParent;
						succMapNode->g = succNodeG;
						PQNode succPQNode;
						succPQNode.key = succMapNode->g;
						succPQNode.id = succRow * GOALMAP_DIM + succCol;
						succPQNode.row = succRow;
						succPQNode.col = succCol;
						goalOpenList->insert(succPQNode);
						succMapNode->setFlag(MOVEFLAG_OPEN);
					}
				}
			}
		}
	}		

	// Too few open cells near the goal for the group (a crowded or walled-in
	// spot): the rest head for the goal itself, rather than for whatever the
	// caller's list held, which gave them "no path".
	fillMissingGroupGoals(goalList, numGoalsFound, numMovers, goal);

	return(numGoalsFound);
}

//---------------------------------------------------------------------------

#define DEBUGJUMPGOALS TRUE

long MoverGroup::calcJumpGoals (Stuff::Vector3D goal, long numMovers, Stuff::Vector3D* goalList, GameObjectPtr DFATarget) {

	long numJumping = 0;

	//-----------------------------
	// First, build the jump map...
	long jumpMap[JUMPMAP_CELL_DIM][JUMPMAP_CELL_DIM];

	//------------------------------------------------------------
	// The initial goal tile is placed at the center of the map...
	int goalCell[2] = {0, 0};
	land->worldToCell(goal, goalCell[0], goalCell[1]);

	int mapCellUL[2] = {0, 0};
	mapCellUL[0] = goalCell[0] - JUMPMAP_CELL_DIM / 2;
	mapCellUL[1] = goalCell[1] - JUMPMAP_CELL_DIM / 2;

	// -1 = OPEN
	// -2 = BLOCKED
	// 0 thru # = already selected for that # mover in the group
	for (long r = 0; r < JUMPMAP_CELL_DIM; r++)
		for (long c = 0; c < JUMPMAP_CELL_DIM; c++) {
			long cellRow = mapCellUL[0] + r;
			long cellCol = mapCellUL[1] + c;
			if (GameMap->inBounds(cellRow, cellCol)) {
				MapCellPtr mapCell = GameMap->getCell(cellRow, cellCol);

				//-----------------------
				// Tile (terrain) type...
				//long tileType = curTile.getTileType();
				if (!mapCell->getPassable())
					jumpMap[r][c] = -2;
				else
					jumpMap[r][c] = -1;

#ifdef USE_OVERLAYS_IN_MC2
				long overlay = mapCell->getOverlay();
				if (OverlayIsBridge[overlay]) {
					switch (overlay) {
						case OVERLAY_WATER_BRIDGE_NS:
						case OVERLAY_RAILROAD_WATER_BRIDGE_NS:
							jumpMap[row][col] = -2;
							jumpMap[row][col + 2] = -2;
							jumpMap[row + 1][col] = -2;
							jumpMap[row + 1][col + 2] = -2;
							jumpMap[row + 2][col] = -2;
							jumpMap[row + 2][col + 2] = -2;
							break;
						case OVERLAY_WATER_BRIDGE_EW:
						case OVERLAY_RAILROAD_WATER_BRIDGE_EW:
							jumpMap[row][col] = -2;
							jumpMap[row][col + 1] = -2;
							jumpMap[row][col + 2] = -2;
							jumpMap[row + 2][col] = -2;
							jumpMap[row + 2][col + 1] = -2;
							jumpMap[row + 2][col + 2] = -2;
							break;
						case OVERLAY_WATER_BRIDGE_NS_DESTROYED:
						case OVERLAY_RAILROAD_WATER_BRIDGE_NS_DESTROYED:
						case OVERLAY_WATER_BRIDGE_EW_DESTROYED:
						case OVERLAY_RAILROAD_WATER_BRIDGE_EW_DESTROYED:
							jumpMap[row][col] = -2;
							jumpMap[row][col + 1] = -2;
							jumpMap[row][col + 2] = -2;
							jumpMap[row + 1][col] = -2;
							jumpMap[row + 1][col + 1] = -2;
							jumpMap[row + 1][col + 2] = -2;
							jumpMap[row + 2][col] = -2;
							jumpMap[row + 2][col + 1] = -2;
							jumpMap[row + 2][col + 2] = -2;
							break;
					}
				}
#endif
				}
			else
				jumpMap[r][c] = -2;
		}

	int moverCount = ObjectManager->getNumMovers();
	for (int i = 0; i < moverCount; i++) {
		MoverPtr mover = ObjectManager->getMover(i);
		if ((mover->getObjectClass() != ELEMENTAL) && (mover != DFATarget) && !mover->isDisabled()) {
			int mapCellRow, mapCellCol;
			mover->getCellPosition(mapCellRow, mapCellCol);
			mapCellRow -= mapCellUL[0];
			mapCellCol -= mapCellUL[1];
			if (inMapBounds(mapCellRow, mapCellCol, JUMPMAP_CELL_DIM, JUMPMAP_CELL_DIM))
				jumpMap[mapCellRow][mapCellCol] = -2;
		}
	}

#ifdef _DEBUG
#if DEBUGJUMPGOALS
	char debugStr[256];
	sprintf(debugStr, "GROUP JUMP(%.2f,%.2f,%.2f)--UL = %d,%d: ", goal.x, goal.y, goal.z,mapCellUL[0], mapCellUL[1]);
#endif
#endif

	//-----------------------------------------------------------------
	// Now, for each jumper, select a closest cell to the goal, mark it
	// as theirs and close it...
	for (int i = 0; i < numMovers; i++) {
		//int startCellRow = 0;
		//int startCellCol = 0;

		int curCellRow = goalCell[0] - mapCellUL[0];
		int curCellCol = goalCell[1] - mapCellUL[1];
		bool notFound = true;
		int spiralIndex = 0;
		while (notFound) {
			if (jumpMap[curCellRow][curCellCol] == -1) {
				// Should check to see if the cell is within range...
				//----------------------------------
				// Found an open cell, so take it...
				jumpMap[curCellRow][curCellCol] = i;
				land->cellToWorld(mapCellUL[0] + curCellRow, mapCellUL[1] + curCellCol, goalList[i]);
				numJumping++;
				notFound = false;
#ifdef _DEBUG
#if DEBUGJUMPGOALS
				char s[30];
				sprintf(s, "[%d,%d] ", curCellRow, curCellCol);
				appendBounded(debugStr, s);
#endif
#endif
				}
			else {
				//-------------------------------------
				// Go to the next cell in our search...
				do {
					if (spiralIndex == (JUMPMAP_CELL_DIM * JUMPMAP_CELL_DIM * 2)) {
						goalList[i].x = -99999.0;
						goalList[i].y = -99999.0;
						goalList[i].z = -99999.0;
						notFound = false;
						break;
					}
					curCellRow += CellSpiralIncrement[spiralIndex++];
					curCellCol += CellSpiralIncrement[spiralIndex++];
				} while (!inMapBounds(curCellRow, curCellCol, JUMPMAP_CELL_DIM, JUMPMAP_CELL_DIM));
			}
		}
	}

	return(numJumping);
}

//---------------------------------------------------------------------------

long MoverGroup::calcJumpGoals (Stuff::Vector3D goal, Stuff::Vector3D* goalList, GameObjectPtr DFATarget) {

	return(calcJumpGoals(goal, numMovers, goalList, DFATarget));
}
