--!strict
-- Black Bean: Agent Buttons sends a party from Gold Beach Resort into a private Water Park
local boss = require("lib/boss")

local blackBean = {}

blackBean.npc = {
	agent = 9270115,
	exitAgent = 9270116,
}

blackBean.field = {
	goldBeach = 120040000,
	waterPark = 555001400,
}

local SUMMON_X = -400
local GROUND_Y = 116

blackBean.mode = {
	normal = {
		key = "normal",
		label = "Black Bean",
		event = "black_bean",
		difficulty = 1,
		fields = { blackBean.field.waterPark },
		encounter = {
			boss = 9420620,
			summonX = SUMMON_X,
			summonY = GROUND_Y,
		},
	} :: boss.Mode,
}

local modes: { boss.Mode } = { blackBean.mode.normal }
blackBean.modes = modes

blackBean.boss = boss.define({
	group = "black_bean",
	modes = modes,
	pickMode = "menu",
	text = {
		menu = `Black Bean is loose in the #b#m{blackBean.field.waterPark}##k and Little Richie can't hold him. Who's going in?`,
		notLeader = "I only brief whoever is in charge. Form a party, and have its leader talk to me.",
		confirm = function(mode: boss.Mode): string
			return `Will your party take on #b{mode.label}#k? Your whole party will come along.`
		end,
		declined = "Come back when you're ready. He isn't going anywhere.",
		leave = "Head back to Gold Beach Resort? You can't come back into this fight.",
		notInside = "Meet me on Gold Beach Resort if you want in on this.",
	},
	exit = blackBean.field.goldBeach,
	returnField = blackBean.field.goldBeach,
	fightSeconds = 30 * 60,
	afterClear = "loot",
	lootSeconds = 3 * 60,
	showClock = true,
	strictPortals = true,
	startOn = "enter",
})

function blackBean.start(npc: Npc, user: User)
	if user.fieldId ~= blackBean.field.goldBeach or user.instanceId ~= 0 then
		npc:sayOk("Meet me on Gold Beach Resort if you want in on this.")
		return
	end
	blackBean.boss:acceptParty(npc, user)
end

function blackBean.leave(npc: Npc, user: User)
	if user.fieldId == blackBean.field.waterPark and user.instanceId == 0 then
		user:warp(blackBean.field.goldBeach)
		return
	end
	blackBean.boss:leave(npc, user)
end

return blackBean
