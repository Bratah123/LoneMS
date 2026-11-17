--!strict
local boss = require("lib/boss")

local horntail = {}

local SUMMON_Y = 250

horntail.mode = {
	easy = {
		key = "easy",
		label = "Easy Horntail",
		event = "horntail_easy",
		difficulty = 0,
		fields = { 240060002, 240060102, 240060300 },
		encounter = {
			headSummoner1 = 8810212,
			headSummoner2 = 8810213,
			mainSummoner = 8810215,
			summonX = 71,
			summonY = SUMMON_Y,
		},
	} :: boss.Mode,
	normal = {
		key = "normal",
		label = "Normal Horntail",
		event = "horntail",
		difficulty = 1,
		fields = { 240060000, 240060100, 240060200 },
		encounter = {
			headSummoner1 = 8810024,
			headSummoner2 = 8810025,
			mainSummoner = 8810026,
			summonX = 71,
			summonY = SUMMON_Y,
		},
	} :: boss.Mode,
	chaos = {
		key = "chaos",
		label = "Chaos Horntail",
		event = "horntail_chaos",
		difficulty = 3,
		fields = { 240060001, 240060101, 240060201 },
		encounter = {
			headSummoner1 = 8810128,
			headSummoner2 = 8810129,
			mainSummoner = 8810130,
			summonX = 128,
			summonY = SUMMON_Y,
		},
	} :: boss.Mode,
}

local modes: { boss.Mode } = { horntail.mode.easy, horntail.mode.normal, horntail.mode.chaos }
horntail.modes = modes

horntail.boss = boss.define({
	group = "horntail",
	modes = modes,
	pickMode = "menu",
	text = {
		menu = "Organize the Horntail Party. Which Horntail will your party face?",
		notLeader = "Only the party leader can enter. Form a party, and have its leader talk to me.",
		confirm = function(mode: boss.Mode): string
			return `Will your party enter #b{mode.label}#k? Your whole party will come along.`
		end,
		leave = "Do you want to leave? You will not be able to come back.",
		notInside = "The Crystal of Roots glows quietly.",
	},
	exit = "forcedReturn",
	exitPortal = "sp",
	fightSeconds = 60 * 60,
	afterClear = "loot",
	lootSeconds = 2 * 60,
	startOn = "enter",
})

return horntail
