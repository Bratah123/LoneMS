--!strict
local core = require("lib/black_heaven_core")
local common = require("lib/black_heaven_act1_common")
local mine = require("lib/black_heaven_act1_mine")
local mind = require("lib/black_heaven_act1_mind")

local F = common.field
local S = common.step

local mindscapeSeconds = 30 * 60

local enter: { [string]: (User, Field) -> () } = {}
local portal: { [string]: (User, Portal) -> () } = {}
local npc: { [string]: (Npc, User) -> () } = {}
local reactor: { [string]: (User, Reactor) -> () } = {}
local quest: { [number]: core.QuestScripts } = {}

local function merge<T>(into: { [string]: T }, from: { [string]: T })
	for name, handler in from do
		assert(into[name] == nil, `black heaven act 1 handles {name} twice`)
		into[name] = handler
	end
end

local function mergeQuests(from: { [number]: core.QuestScripts })
	for id, scripts in from do
		assert(quest[id] == nil, `black heaven act 1 handles quest {id} twice`)
		quest[id] = scripts
	end
end

merge(enter, mine.enter)
merge(enter, mind.enter)
merge(portal, mine.portal)
merge(portal, mind.portal)
merge(npc, mine.npc)
merge(npc, mind.npc)
merge(reactor, mind.reactor)
mergeQuests(mine.quest)
mergeQuests(mind.quest)

local act: core.Act = {
	number = common.number,
	chapters = {
		{
			key = "opening",
			entry = F.nightSky,
			fields = { F.nightSky, F.defined },
			step = S.lair,
		},
		{
			key = "airship",
			entry = F.airship,
			fields = { F.airship, F.skyJump },
			step = S.lair,
		},
		{
			key = "mine",
			entry = F.landing,
			checkpoint = F.landing,
			fields = { F.landing, F.den1, F.den2, F.den3, F.den4, F.den5 },
			step = S.lair,
			scaling = true,
			hooks = mine.hooks.mine,
		},
		{
			key = "wire",
			entry = F.wireRoute,
			fields = { F.wireRoute, F.wireClimb, F.railway, F.siloArrival },
			step = S.boogies,
			hooks = mine.hooks.wire,
		},
		{
			key = "silo",
			entry = F.siloChain,
			fields = { F.siloChain },
			step = S.boogies,
		},
		{
			key = "escape",
			entry = F.siloRun,
			fields = { F.siloRun, F.chase, F.cliff, F.dropship },
			step = S.boogies,
			hooks = mine.hooks.escape,
		},
		{
			key = "ereve",
			entry = F.ereveMorning,
			checkpoint = F.ereveRoad,
			fields = { F.ereveMorning, F.ereveRoad, F.ereveGarden, F.edelstein },
			step = S.forest,
			returnTo = "checkpoint",
		},
		{
			key = "hospital",
			entry = F.hospital,
			checkpoint = F.hospital,
			fields = { F.hospital, F.mind1, F.mind2, F.mind3, F.meanwhile, F.mind4, F.hospitalAfter, F.corridor },
			step = S.forest,
			scaling = true,
			timeLimit = mindscapeSeconds,
			showClock = true,
			returnTo = "checkpoint",
			hooks = mind.hooks.hospital,
		},
	},
	enter = enter,
	portal = portal,
	quest = quest,
	npc = npc,
	reactor = reactor,
	item = {},
}

return act
