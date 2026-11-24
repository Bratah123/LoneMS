--!strict
-- Jenn's Escape party quest (PQuest.img 1215, prisonBreak): the fields, mobs, items, rules and lines its scripts share
local escape = {}

escape.event = "escape"
escape.pquest = 1215

escape.field = {
	guestHouse = 910002000,
	guestHouseAdvanced = 910002020,
	exit = 921160000,
	hiddenTower = 921160100,
	path = 921160200,
	darkTower1 = 921160300,
	darkTower6 = 921160350,
	secretDoor = 921160400,
	lastTrap = 921160500,
	aerialPrison = 921160600,
	guardRoom = 921160700,
}

escape.npc = {
	jenn = 9020005,
	capturedExplorer = 9020008,
}

escape.item = {
	prisonKey = 4001528,
	guardKey = 4001534,
}

escape.mob = {
	boar = 9300452,
	ani = 9300454,
}

escape.stage = {
	maze = 3,
	prison = 6,
	ani = 7,
}

-- Dark Tower 1-6: the four rooms each one's doors lead to, the GMS room graph
escape.maze = {
	[921160300] = { 921160310, 921160320, 921160330, 921160340 },
	[921160310] = { 921160300, 921160320, 921160330, 921160340 },
	[921160320] = { 921160300, 921160310, 921160330, 921160340 },
	[921160330] = { 921160300, 921160310, 921160320, 921160340 },
	[921160340] = { 921160300, 921160320, 921160330, 921160350 },
	[921160350] = { 921160300, 921160320, 921160330, 921160340 },
}
escape.doorPrefix = "miro"
escape.doorCount = 4

-- The Captured Explorer's Map.wz life spot (hide 1) in each stage field
escape.explorerSpot = {
	[921160100] = { x = -321, y = 157 },
	[921160200] = { x = -1058, y = -79 },
	[921160350] = { x = -329, y = 159 },
	[921160400] = { x = 2836, y = -145 },
	[921160500] = { x = -329, y = 159 },
	[921160600] = { x = 652, y = -152 },
	[921160700] = { x = -2161, y = -186 },
}

-- Aerial Prison reactors 9211000 (ambush box), 9212000 (key box), 9218000 (gate), break (9219000, states 0-4)
escape.reactor = {
	mobBox = 9211000,
	keyBox = 9212000,
	gate = 9218000,
	gateOpen = 1,
	gateCount = 4,
	breakName = "break",
}
-- Ani's own summon, MobSkill 200 level 239, is 6 Prison Guard Boars
escape.ambushCount = 6

-- Map.wz footholds 4-7 of 921160700 run along y -181 from x -2183 to -194
escape.aniSpawn = { x = -1188, y = -181 }

escape.finalExpPercent = 5
escape.beltPrice = 40
escape.belts = { 1132094, 1132095, 1132096, 1132097, 1132098 }
-- QuestEx 1215 have: the quest window's #jhave# reads Acquire above 0
escape.recordHave = "have"

-- The LP 186 FloatNotice art: index 64, the Escape art by the v176 enum (not seen in game)
escape.notice = { type = 64, ms = 7000 }

-- LevelUpGuide 26: the objective of each stage, by field
escape.stageNotice = {
	[921160100] = "Evade the obstacles and infiltrate the prison.",
	[921160200] = "Eliminate all guards on the map.",
	[921160300] = "Make it through the maze and find the prison entrance.",
	[921160310] = "Make it through the maze and find the prison entrance.",
	[921160320] = "Make it through the maze and find the prison entrance.",
	[921160330] = "Make it through the maze and find the prison entrance.",
	[921160340] = "Make it through the maze and find the prison entrance.",
	[921160400] = "Eliminate all guards protecting the prison door.",
	[921160500] = "Evade the booby traps and get into the Aerial Prison.",
	[921160600] = "Eliminate all guards and find the Prison Key.",
	[921160700] = "Defeat Prison Guard Ani and free the prisoners.",
}
escape.foundLine = "You've found the door that leads to the Aerial Prison!"
escape.ambushLine = "The guards heard you!"
escape.prisonFreeLine = "Every prison door is open. The guards have fled!"
escape.aniDownLine = "Prison Guard Ani is defeated! Talk to the Captured Explorer to leave."

function escape.isEntryField(fieldId: number): boolean
	return fieldId == escape.field.guestHouse or fieldId == escape.field.guestHouseAdvanced
end

-- The maze door of a portal name, miro0 to miro3, nil for another portal
function escape.doorOf(name: string): number?
	if string.sub(name, 1, #escape.doorPrefix) ~= escape.doorPrefix then
		return nil
	end
	local door = tonumber(string.sub(name, #escape.doorPrefix + 1))
	if door == nil or door ~= math.floor(door) or door < 0 or door >= escape.doorCount then
		return nil
	end
	return door
end

-- Leaves the run (warping the whole party out) or any Escape field for Hidden Tower Entrance after a yes
function escape.askLeave(speaker: Npc, user: User)
	local run = user.partyQuest
	if run ~= nil then
		local prompt: string? = nil
		if run.state.aniDown == true then
			prompt = "The prisoners are free thanks to you! Shall we all leave the Dark Tower?"
		end
		require("lib/party_quest").askQuit(speaker, user, prompt)
		return
	end
	if speaker:askYesNo("Do you want to leave the Dark Tower?") then
		user:warp(escape.field.exit)
	end
end

return escape
