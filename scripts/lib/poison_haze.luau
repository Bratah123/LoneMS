--!strict
-- Forest of Poison Haze (Ellin PQ, 930000000-930000800): shared constants, maze builder, spawns and exchange table
local poisonHaze = {}

poisonHaze.event = "poison_haze"

poisonHaze.field = {
	guestHouse = 910002010,
	ellinForest = 300030010,
	entrance = 930000000,
	trees = 930000100,
	puddle = 930000200,
	maze = 930000300,
	capture = 930000400,
	jump = 930000500,
	boss = 930000600,
	reward = 930000700,
	exit = 930000800,
}

poisonHaze.stage = {
	entrance = 1,
	trees = 2,
	puddle = 3,
	maze = 4,
	capture = 5,
	jump = 6,
	boss = 7,
	reward = 8,
	exit = 9,
}

poisonHaze.npc = {
	entry = 2133000,
	ellin = 2133001,
	milepost = 2133002,
	sprite = 2133004,
}

poisonHaze.item = {
	purificationMarble = 2270004,
	concentratedPoison = 4001161,
	dilutedPoison = 4001162,
	purpleStone = 4001163,
	golemMarble = 4001164,
	monsterMarble = 4001169,
	altaireFragment = 4001198,
}

poisonHaze.mob = {
	tree = 9300172,
	bug = 9300173,
	spright = 9300175,
	golem1 = 9300180,
	golem2 = 9300181,
	golem3 = 9300182,
}

poisonHaze.reactor = {
	puddle = 3002000,
	spine = 3009000,
	box = 3002001,
	altar = 3001000,
	fountain = 3008000,
}

-- UI/UIWindow.img/FloatNotice/32 (EllinPQ)
poisonHaze.notice = {
	type = 32,
	ms = 7000,
}

poisonHaze.rules = {
	timeLimit = 1200,
	levelMin = 70,
	memberMin = 3,
	memberMax = 6,
	dailyLimit = 5,
	stageExpPercent = 2,
	finalExpPercent = 5,
	fountainExpPercent = 5,
	partyPoints = 10,
	fastClearSeconds = 15 * 60,
	fastFragments = 2,
	baseFragments = 1,
	purificationGrant = 10,
	marblesGoal = 20,
	sprightCount = 20,
	sprightTopUpSeconds = 5,
	boxCount = 9,
	maxStoneReissues = 3,
	mazeAttempts = 8,
}

poisonHaze.spot = {
	puddleDrop = { x = 1057, y = 188 },
	-- Next to Ellin (76, -240) on the upper platform of 930000400
	captureSprite = { x = -24, y = -243 },
	-- Sprite 2133004's foothold in 930000500
	jumpSprite = { x = 106, y = 150 },
	-- Foothold directly under altar 3001000 (392, -73) in 930000600
	golemSpawn = { x = 392, y = 150 },
}

-- Map.wz 930000400 life entries for 9300175 Poisoned Spright
poisonHaze.sprightSpawns = {
	{ x = -1314, y = -210 },
	{ x = -1180, y = -210 },
	{ x = -1019, y = -210 },
	{ x = -1326, y = 150 },
	{ x = -1109, y = 150 },
	{ x = -892, y = 150 },
	{ x = -682, y = 150 },
	{ x = -473, y = 150 },
	{ x = -241, y = 150 },
	{ x = -17, y = 150 },
	{ x = 164, y = 150 },
	{ x = 348, y = 150 },
	{ x = 523, y = 150 },
	{ x = 706, y = 150 },
	{ x = 914, y = 150 },
	{ x = 1060, y = 150 },
	{ x = 815, y = -210 },
	{ x = 857, y = -210 },
	{ x = 1033, y = -210 },
	{ x = 1190, y = -210 },
}

export type EarringStep = { item: number, name: string, from: number?, fragments: number }

poisonHaze.earrings = {
	{ item = 1032060, name = "Altaire Earrings", fragments = 10 },
	{ item = 1032061, name = "Glittering Altaire Earrings", from = 1032060, fragments = 10 },
} :: { EarringStep }

poisonHaze.stageNotice = {
	[930000000] = "The forest is choked by poison haze. Follow Ellin's lead.",
	[930000100] = "Defeat every Poisoned Lord Tree to open the way.",
	[930000200] = "Collect Concentrated Poison, purify it at the water, and use it to break the spine.",
	[930000300] = "Find Ellin somewhere in the haze.",
	[930000400] = "Take Purification Marbles from Ellin and capture weakened Sprights.",
	[930000500] = "One of these boxes holds the Purple Stone of Magic.",
	[930000600] = "Place the stone on the altar to face what poisons the forest.",
	[930000700] = "Talk to Ellin.",
}

local kStartRoom = "01st"
local kGoalRoom = "11st"

local kNonGoalRooms = { "01st", "02st", "03st", "05st", "06st", "07st", "09st", "10st" }

local kRoomDoors: { [string]: { string } } = {
	["01st"] = { "001E", "001S" },
	["02st"] = { "002W", "002E", "002S" },
	["03st"] = { "003W", "003S" },
	["05st"] = { "005N", "005E", "005S" },
	["06st"] = { "006W", "006E", "006N", "006S" },
	["07st"] = { "007W", "007N", "007S" },
	["09st"] = { "009N", "009E" },
	["10st"] = { "010W", "010N", "010E" },
}

local kDoorOrder = {
	"001E", "001S",
	"002W", "002E", "002S",
	"003W", "003S",
	"005N", "005E", "005S",
	"006W", "006E", "006N", "006S",
	"007W", "007N", "007S",
	"009N", "009E",
	"010W", "010N", "010E",
}

local kDoorOwner: { [string]: string } = {}
local kGoalEligibleDoors: { string } = {}
for room, doors in kRoomDoors do
	for _, door in doors do
		kDoorOwner[door] = room
		if room ~= "01st" and room ~= "02st" then
			table.insert(kGoalEligibleDoors, door)
		end
	end
end

-- Plain 3x3 grid fallback if 8 random draws all fail reachability
local kGridMaze: { [string]: string } = {
	["001E"] = "02st", ["001S"] = "05st",
	["002W"] = "01st", ["002E"] = "03st", ["002S"] = "06st",
	["003W"] = "02st", ["003S"] = "07st",
	["005N"] = "01st", ["005E"] = "06st", ["005S"] = "09st",
	["006W"] = "05st", ["006E"] = "07st", ["006N"] = "02st", ["006S"] = "10st",
	["007W"] = "06st", ["007N"] = "03st", ["007S"] = "11st",
	["009N"] = "05st", ["009E"] = "10st",
	["010W"] = "09st", ["010N"] = "06st", ["010E"] = "11st",
}

local function canReachGoal(maze: { [string]: string }): boolean
	local visited: { [string]: boolean } = { [kStartRoom] = true }
	local queue: { string } = { kStartRoom }
	local head = 1
	while head <= #queue do
		local room = queue[head]
		head += 1
		local doors = kRoomDoors[room]
		if doors ~= nil then
			for _, door in doors do
				local target = maze[door]
				if target == kGoalRoom then
					return true
				end
				if target ~= nil and visited[target] ~= true then
					visited[target] = true
					table.insert(queue, target)
				end
			end
		end
	end
	return false
end

local function randomOtherRoom(ownRoom: string): string
	local choices: { string } = {}
	for _, room in kNonGoalRooms do
		if room ~= ownRoom then
			table.insert(choices, room)
		end
	end
	return choices[math.random(1, #choices)]
end

function poisonHaze.rollMaze(): { [string]: string }
	for _ = 1, poisonHaze.rules.mazeAttempts do
		local maze: { [string]: string } = {}
		local firstGoal = math.random(1, #kGoalEligibleDoors)
		local secondGoal = math.random(1, #kGoalEligibleDoors - 1)
		if secondGoal >= firstGoal then
			secondGoal += 1
		end
		local goalA = kGoalEligibleDoors[firstGoal]
		local goalB = kGoalEligibleDoors[secondGoal]
		for _, door in kDoorOrder do
			if door == goalA or door == goalB then
				maze[door] = kGoalRoom
			else
				maze[door] = randomOtherRoom(kDoorOwner[door])
			end
		end
		if canReachGoal(maze) then
			return maze
		end
	end
	return table.clone(kGridMaze)
end

function poisonHaze.describeMaze(maze: { [string]: string }): string
	local parts: { string } = {}
	for _, door in kDoorOrder do
		table.insert(parts, `{door}->{maze[door] or "?"}`)
	end
	return table.concat(parts, " ")
end

function poisonHaze.mazeDoor(user: User, portal: Portal)
	local run = user.partyQuest
	if run == nil or user.fieldId ~= poisonHaze.field.maze or run.stage ~= poisonHaze.stage.maze then
		return
	end
	local maze = run.state.maze
	if type(maze) ~= "table" then
		return
	end
	local target = maze[portal.name]
	if type(target) == "string" then
		user:teleport(target)
	end
end

return poisonHaze
