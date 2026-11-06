--!strict
-- The Cannoneer creation tutorial: Coco Island (Quest.wz 2560-2574) and the cannon launch to Kyrin
local advancement = require("lib/job_advancement")
local direction = require("lib/direction")

local cannoneer = {}

cannoneer.kNotStarted = 0
cannoneer.kStarted = 1
cannoneer.kCompleted = 2
-- game::field::kSharedInstance, the instance id of a field nobody owns
cannoneer.kSharedInstance = 0

local beginner = 0

cannoneer.quest = {
	newAdventure = 2573,
	monkeyOfDestiny = 2560,
	restAndRecover = 2561,
	areWeAlone = 2562,
	strandedCutter = 2563,
	stranded1 = 2564,
	stranded2 = 2565,
	replacementPart = 2566,
	farewellMonkey = 2567,
	backAgain = 2574,
	greatEscape = 2568,
	myFriendMonkey = 2569,
	jobAdvancement = 2570,
	trailblazing1 = 1427,
}

cannoneer.field = {
	towardsMapleIsland = 3000600,
	ship = 3000000,
	monkeyDirection = 912060100,
	shallowBeach = 3000100,
	survivorsHut = 3000200,
	cocoIslandBeach = 3000300,
	cocoIslandSea = 3000400,
	otherSide = 3000500,
	rocketStart = 912060200,
	rocketLaunch = 912060300,
	rocketLand = 912060400,
	bedroom = 912060500,
	navigationRoom = 120000101,
}

cannoneer.npc = {
	skipper = 1096000,
	reiting = 1096001,
	skipperAndReiting = 1096002,
	monkey = 1096003,
	bedroomMonkey = 1096004,
	cutter = 1096005,
	engineerCutter = 1096006,
	jrBalrog = 1096008,
	balrogSummonEffect = 1096011,
	cannonBallFired = 1096012,
	kyrin = 1090000,
}

cannoneer.item = {
	apple = 2010000,
	yellowStarfishLeg = 4033072,
	kindling = 4032980,
	ignitionDevice = 4032985,
}

-- The solo events of the linked copies 3000000-3000009 and 912060200-912060209
cannoneer.event = {
	ship = "cannon_ship",
	launch = "cannon_launch",
}

-- The Navigation Room spawn point, where Kyrin waits
cannoneer.navigationRoomPortal = 0

local reservedPath = "Effect/Direction4.img/cannonshooter/"
local effectPath = "Effect/Direction4.img/effect/cannonshooter/"
local hintPath = "UI/tutorial.img/cannon/"

-- A reserved scene of Effect.wz Direction4 cannonshooter (Scene00, out01, face02, ...)
function cannoneer.scene(name: string): string
	return reservedPath .. name
end

-- An LP 640 visual of Direction4 effect/cannonshooter (balog/0, User/2, flying/0, ...)
function cannoneer.effect(name: string): string
	return effectPath .. name
end

-- The UI tutorial.img cannon hints over the avatar: 2 is the apple's, the others follow their portals
cannoneer.hint = {
	attack = 0,
	loot = 1,
	inventory = 2,
	reactor = 3,
}

function cannoneer.showHint(user: User, index: number)
	user:showAvatarOriented(hintPath .. tostring(index))
end

function cannoneer.isStarted(user: User, questId: number): boolean
	return user:questState(questId) == cannoneer.kStarted
end

-- A Cannoneer Beginner, the only character the tutorial fields play for
function cannoneer.isTutorialBeginner(user: User): boolean
	return user.subJob == advancement.cannoneerSubJob and user.job == beginner
end

-- The emotion scenes face00-face05 of the tutorial
function cannoneer.face(user: User, index: number)
	user:showReservedEffect(cannoneer.scene(`face0{index}`))
end

-- A field script's private copy: moves the user into its own instance first
function cannoneer.enterSolo(user: User, fieldId: number, event: string)
	if user.instanceId == cannoneer.kSharedInstance then
		user:createInstance(event, fieldId)
	end
end

-- A walking scene: LP 600 only, so the forced input still moves the avatar
function cannoneer.beginWalk(user: User)
	direction.begin(user, { lock = false })
end

-- A still scene: the UI and keys locked as well, so no dialog may open in it
function cannoneer.beginStill(user: User)
	direction.begin(user)
end

-- The New Adventure Begins (2573) at Skipper: the voyage in a ship of the user's own
function cannoneer.boardShip(npc: Npc, user: User)
	local quest = user:quest(cannoneer.quest.newAdventure)
	if quest.state == cannoneer.kNotStarted then
		npc:sayNext("Greetings! Isn't this just the perfect weather for a journey? I'm Skipper, the captain of this fine ship. You must be a new Explorer, eh? Nice to meet you.")
		if not npc:askAccept("We're not quite ready to leave, so feel free to look around the ship while we're waiting.") then
			npc:sayOk("Hey, take it easy! Sometimes you just gotta wait.")
			return
		end
	end
	npc:sayNext("Looks like we're all set! I think this is going to be a great voyage. Let's get underway.")
	if quest.state == cannoneer.kNotStarted and not quest:start() then
		npc:sayOk("Hold on, we're not quite ready to depart.")
		return
	end
	user:createInstance(cannoneer.event.ship, cannoneer.field.ship)
end

-- The Great Escape! (2568) at Cutter: the cannon launch in a copy of the user's own
function cannoneer.launchCannon(user: User)
	user:createInstance(cannoneer.event.launch, cannoneer.field.rocketStart)
end

-- A tutorial scene that cannot play any more: the modes off and the user on its way
function cannoneer.skipTo(user: User, fieldId: number)
	direction.finish(user)
	user:warp(fieldId)
end

return cannoneer
