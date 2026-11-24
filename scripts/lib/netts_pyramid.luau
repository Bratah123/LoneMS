--!strict
-- Nett's Pyramid (PQuest.img 1211): the Obelisk defense, its two modes and Duarte's exchange
local nettsPyramid = {}

nettsPyramid.field = {
	partyQuestEntrance = 910002000,
	lobby = 926010000,
	normal = 926010100,
	hard = 926010300,
	exit = 926020001,
}

nettsPyramid.npc = 2103013
nettsPyramid.emerald = 4001623
nettsPyramid.emeraldsPerExchange = 40

-- The exchange: belt, shoes and a 15-day ring, 40 Emeralds each (GMS wiki)
nettsPyramid.exchange = {
	{ item = 1132013 },
	{ item = 1072619 },
	{ item = 1112682, days = 15 },
}

-- Levels and Party Points per mode, a server choice after the GMS bands
nettsPyramid.modes = {
	normal = { event = "netts_pyramid_normal", field = 926010100, levelMin = 80, levelMax = 0, partyPoints = 10, label = "Normal (Lv. 80+)" },
	hard = { event = "netts_pyramid_hard", field = 926010300, levelMin = 90, levelMax = 0, partyPoints = 15, label = "Hard (Lv. 90+)" },
}

-- Seconds the result window shows before the party moves on
local kResultShowSeconds = 10
local kExitRoomSeconds = 60
local kDailyQuest = 7242
local kDailyLimit = 10
local kDefenseStage = 1

local function logRun(instance: Instance, text: string)
	log(`[Instance {instance.id}] Nett's Pyramid: {text}`)
end

local function giveEmeralds(instance: Instance, waves: number)
	if waves <= 0 then
		return
	end
	for _, characterId in instance:members() do
		-- A full Etc tab drops them at the member's feet, false means neither
		if not instance:giveItem(characterId, nettsPyramid.emerald, waves) then
			logRun(instance, `character {characterId} lost {waves} Emeralds`)
		end
	end
end

function nettsPyramid.partyQuest(mode: string): { [string]: any }
	local settings = nettsPyramid.modes[mode]
	assert(settings ~= nil, "unknown Nett's Pyramid mode")
	return {
		pquest = 1211,
		entryFields = { nettsPyramid.field.lobby },
		solo = true,
		levelMin = settings.levelMin,
		levelMax = settings.levelMax,
		daily = { quest = kDailyQuest, limit = kDailyLimit },
		partyPoints = settings.partyPoints,
		mobScaling = "party",
		rejoin = false,
		showClock = false,
		leaderLeave = "continue",
	}
end

-- The event table without its partyQuest, which each event file sets itself
function nettsPyramid.event(mode: string): { [string]: any }
	local settings = nettsPyramid.modes[mode]
	assert(settings ~= nil, "unknown Nett's Pyramid mode")
	local defenseField: number = settings.field
	return {
		fields = { defenseField, nettsPyramid.field.exit },
		returnField = nettsPyramid.field.lobby,
		showClock = false,
		stages = {
			{ field = defenseField, clear = { kind = "script" } },
			{ field = nettsPyramid.field.exit, reward = true, timeLimit = kExitRoomSeconds },
		},
		onStageEnter = function(instance: Instance, user: User, stage: number)
			if stage == kDefenseStage and not instance:startDefense(defenseField) then
				logRun(instance, `the defense of {defenseField} did not start`)
			end
		end,
		onDefenseEnd = function(instance: Instance, fieldId: number, result: string, waves: number, life: number)
			logRun(instance, `{result} on {fieldId} after {waves} waves with {life} life`)
			giveEmeralds(instance, waves)
			if result == "cleared" then
				instance:clearStage()
				instance:setTimer("exit", kResultShowSeconds)
			else
				instance:setTimer("fail", kResultShowSeconds)
			end
		end,
		onTimer = function(instance: Instance, name: string)
			if name == "exit" then
				instance:warpAll(nettsPyramid.field.exit)
			elseif name == "fail" then
				-- instance:fail would play the fail screen over the result window
				logRun(instance, "the Obelisk fell, closing")
				instance:finish()
			end
		end,
	}
end

return nettsPyramid
