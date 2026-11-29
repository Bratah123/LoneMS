--!strict
local core = require("lib/black_heaven_core")
local common = require("lib/black_heaven_act2_common")
local farewell = require("lib/black_heaven_act2_farewell")
local lumiere = require("lib/black_heaven_act2_lumiere")
local battle = require("lib/black_heaven_act2_battle")
local fog = require("lib/black_heaven_act2_fog")

local F = common.field
local S = common.step

local enter: { [string]: (User, Field) -> () } = {}
local portal: { [string]: (User, Portal) -> () } = {}
local npc: { [string]: (Npc, User) -> () } = {}
local quest: { [number]: core.QuestScripts } = {}

local function merge<T>(into: { [string]: T }, from: { [string]: T })
	for name, handler in from do
		assert(into[name] == nil, `black heaven act 2 handles {name} twice`)
		into[name] = handler
	end
end

local function mergeQuests(from: { [number]: core.QuestScripts })
	for id, scripts in from do
		assert(quest[id] == nil, `black heaven act 2 handles quest {id} twice`)
		quest[id] = scripts
	end
end

merge(enter, farewell.enter)
merge(enter, lumiere.enter)
merge(enter, battle.enter)
merge(enter, fog.enter)
merge(portal, farewell.portal)
merge(portal, lumiere.portal)
merge(portal, battle.portal)
merge(portal, fog.portal)
merge(npc, farewell.npc)
mergeQuests(lumiere.quest)
mergeQuests(battle.quest)

local act: core.Act = {
	number = common.number,
	chapters = {
		{
			key = "farewell",
			entry = F.departure,
			fields = {
				F.farewellCommon,
				F.farewellCygnus,
				F.farewellPhantom,
				F.evanLivingRoom,
				F.evanYard,
				F.evanYardAfter,
				F.lumiYard,
				F.demonYard,
				F.resistanceSquare,
				F.resistanceQuiet,
				F.dualRoom,
				F.dualRoomAfter,
				F.adventurerHill,
				F.boarding,
				F.departure,
				F.view,
			},
			step = S.stomach,
		},
		{
			key = "sail",
			entry = F.frontDeck,
			checkpoint = F.frontDeck,
			fields = { F.frontDeck, F.centralDeck, F.mainDeck, F.sparrowFront, F.sparrowCentral },
			step = S.stomach,
			scaling = true,
		},
		{
			key = "lumiere",
			entry = F.waistDeck,
			checkpoint = F.waistDeck,
			fields = { F.waistDeck, F.conference, F.hallway, F.storage, F.tiedUp },
			step = S.disguise,
			scaling = true,
			hooks = lumiere.hooks.lumiere,
		},
		{
			key = "raid",
			entry = F.raidStorage,
			checkpoint = F.raidStorage,
			fields = { F.raidStorage, F.corridor1, F.corridor2, F.corridor3, F.raidWaist, F.corridor4, F.corridor5 },
			step = S.intruders,
			scaling = true,
		},
		{
			key = "battle",
			entry = F.battleDeck,
			checkpoint = F.battleDeck,
			fields = { F.battleDeck, F.deck1, F.deck2, F.deck3, F.deck4, F.deck5, F.deck6, F.aboveDeck, F.inFog, F.revealed },
			step = S.shapeshifter,
			scaling = true,
			hooks = battle.hooks.battle,
		},
		{
			key = "fog",
			entry = F.midnight,
			checkpoint = F.nightHallway,
			fields = {
				F.midnight,
				F.nightConference,
				F.nightWaist,
				F.nightWaistChase,
				F.nightHallway,
				F.bedroom1,
				F.bedroom2,
				F.bedroom3,
				F.barrelDeck,
				F.blueprintDeck,
			},
			step = S.francis,
			scaling = true,
			hooks = fog.hooks.fog,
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
