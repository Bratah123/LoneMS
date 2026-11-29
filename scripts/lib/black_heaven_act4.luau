--!strict
local core = require("lib/black_heaven_core")
local common = require("lib/black_heaven_act4_common")
local scrapyard = require("lib/black_heaven_act4_scrapyard")
local refuge = require("lib/black_heaven_act4_refuge")
local deck = require("lib/black_heaven_act4_deck")

local F = common.field
local S = common.step

local enter: { [string]: (User, Field) -> () } = {}
local portal: { [string]: (User, Portal) -> () } = {}
local npc: { [string]: (Npc, User) -> () } = {}
local quest: { [number]: core.QuestScripts } = {}

local function merge<T>(into: { [string]: T }, from: { [string]: T })
	for name, handler in from do
		assert(into[name] == nil, `black heaven act 4 handles {name} twice`)
		into[name] = handler
	end
end

local function mergeQuests(from: { [number]: core.QuestScripts })
	for id, scripts in from do
		assert(quest[id] == nil, `black heaven act 4 handles quest {id} twice`)
		quest[id] = scripts
	end
end

for _, part in { scrapyard, refuge, deck } do
	merge(enter, part.enter)
	merge(portal, part.portal)
	merge(npc, part.npc)
	mergeQuests(part.quest)
end

local act: core.Act = {
	number = common.number,
	chapters = {
		{
			key = "crash",
			entry = F.gate,
			checkpoint = F.gateHub,
			fields = { F.gate, F.letter, F.gateHub, F.drop },
			step = S.encounter,
			hooks = common.withChainFallback({}),
		},
		{
			key = "path",
			entry = F.maze,
			fields = { F.maze },
			step = S.encounter,
		},
		{
			key = "stealth",
			entry = F.unholy,
			fields = { F.unholy, F.unseen, F.highPathWalk },
			step = S.encounter,
			hooks = common.withChainFallback(scrapyard.hooks.stealth),
		},
		{
			key = "highpath",
			entry = F.highPathHub,
			fields = { F.highPathHub, F.highDefense, F.androidCrowd, F.shelterWalk },
			step = S.encounter,
			scaling = true,
			hooks = common.withChainFallback(scrapyard.hooks.highpath),
		},
		{
			key = "refuge",
			entry = F.refuge,
			fields = { F.refuge, F.towerView, F.refugeAlarm, F.partsLeftField, F.partsRightField, F.refugeSide },
			step = S.partsLeft,
			scaling = true,
			hooks = common.withChainFallback({}),
		},
		{
			key = "attack",
			entry = F.refugeHub,
			fields = { F.refugeHub, F.refugeDefense, F.tentRoom, F.memory, F.tentAfter },
			step = S.target,
			scaling = true,
			hooks = common.withChainFallback(refuge.hooks.attack),
		},
		{
			key = "tower",
			entry = F.tower,
			fields = { F.tower, F.towerMid, F.towerTop },
			step = S.infiltration,
			hooks = common.withChainFallback(refuge.hooks.tower),
		},
		{
			key = "transmitter",
			entry = F.transmitter,
			fields = { F.transmitter, F.farewell, F.beam, F.leftBehind, F.shipView, F.inspectionEntrance, F.inspection },
			step = S.infiltration,
			hooks = common.withChainFallback(refuge.hooks.transmitter),
		},
		{
			key = "deck",
			entry = F.deckHub,
			fields = {
				F.deckHub,
				F.officers,
				F.deck1,
				F.deck2,
				F.deck3,
				F.deck4,
				F.deck5,
				F.deck6,
				F.deck7,
				F.deck8,
				F.deck9,
				F.flare,
				F.signalFlare,
				F.afterFlare,
				F.wreck,
			},
			step = S.unstoppable,
			scaling = true,
			hooks = common.withChainFallback(deck.hooks.deck),
		},
		{
			key = "chase",
			entry = F.chaseHub,
			fields = { F.chaseHub, F.chase, F.deadEnd, F.aboveDeck },
			step = S.cleared,
			hooks = common.withChainFallback(deck.hooks.chase),
		},
		{
			key = "edelstein",
			entry = F.secretEntrance,
			fields = { F.secretEntrance, F.secretPath, F.hospital, F.heavenView },
			step = S.cleared,
			hooks = common.withChainFallback(deck.hooks.edelstein),
		},
	},
	enter = enter,
	portal = portal,
	quest = quest,
	npc = npc,
	reactor = {},
	item = {},
}

return act
