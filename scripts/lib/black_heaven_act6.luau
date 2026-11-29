--!strict
local core = require("lib/black_heaven_core")
local common = require("lib/black_heaven_act6_common")
local fight = require("lib/black_heaven_act6_fight")
local gelimer = require("lib/black_heaven_act6_gelimer")
local ending = require("lib/black_heaven_act6_end")

local F = common.field
local S = common.step

local storyFightSeconds = 30 * 60

local enter: { [string]: (User, Field) -> () } = {}
local portal: { [string]: (User, Portal) -> () } = {}
local quest: { [number]: core.QuestScripts } = {}
local item: { [number]: (Npc, User, Item) -> () } = {}

local function merge<T>(into: { [string]: T }, from: { [string]: T })
	for name, handler in from do
		assert(into[name] == nil, `black heaven act 6 handles {name} twice`)
		into[name] = handler
	end
end

local function mergeById<T>(into: { [number]: T }, from: { [number]: T })
	for id, handler in from do
		assert(into[id] == nil, `black heaven act 6 handles id {id} twice`)
		into[id] = handler
	end
end

merge(enter, fight.enter)
merge(enter, gelimer.enter)
merge(enter, ending.enter)
merge(portal, fight.portal)
merge(portal, gelimer.portal)
merge(portal, ending.portal)
mergeById(quest, fight.quest)
mergeById(quest, ending.quest)
mergeById(item, ending.item)

local function fightChapter(key: string, room: { fields: { number }, entry: number, encounter: { [string]: number }, lives: { [string]: any } }, hooks: core.Hooks?): core.Chapter
	return {
		key = key,
		entry = room.entry,
		checkpoint = F.lobby,
		fields = room.fields,
		step = S.lotus,
		scaling = true,
		timeLimit = storyFightSeconds,
		showClock = true,
		returnTo = "checkpoint",
		deathReturns = { [room.entry] = room.entry },
		lives = room.lives,
		encounter = room.encounter,
		hooks = hooks,
	}
end

local act: core.Act = {
	number = common.number,
	chapters = {
		{
			key = "lobby",
			entry = F.lobby,
			fields = { F.lobby },
			step = S.lotus,
			returnTo = "checkpoint",
		},
		fightChapter("fight", fight.fights.normal, fight.hooks.fight),
		fightChapter("easy", fight.fights.easy, fight.hooks.easy),
		{
			key = "core",
			entry = F.coreHub,
			fields = { F.coreHub, F.lotusWakes, F.forestOfPeace, F.lastWords },
			step = S.gelimer,
			returnTo = "checkpoint",
		},
		{
			key = "corridors",
			entry = F.corridorHub,
			fields = { F.hoursLater, F.aboveEdelstein, F.corridorHub, F.corridor2, F.corridor3, F.corridor4 },
			step = S.gelimer,
			scaling = true,
			returnTo = "checkpoint",
			hooks = gelimer.hooks.corridors,
		},
		{
			key = "quarters",
			entry = F.quarters,
			fields = { F.quarters, F.gasRoom, F.edelsteinDark, F.edelsteinBombs, F.amongClouds, F.orchidVow },
			step = S.gelimer,
			returnTo = "checkpoint",
		},
		{
			key = "poison",
			entry = F.poisonHub,
			fields = { F.poisonHub, F.duel, F.escapePod, F.podLaunch, F.podBurst },
			step = S.gelimer,
			returnTo = "checkpoint",
			hooks = gelimer.hooks.poison,
		},
		{
			key = "escape",
			entry = F.sinking,
			fields = {
				F.sinking,
				F.pickup,
				F.catwalk1,
				F.catwalk2,
				F.deck1,
				F.deck2,
				F.falling,
				F.warEnded,
				F.lumiereProw,
				F.lumiereDeck,
				F.edelsteinBright,
			},
			step = S.ending,
			returnTo = "checkpoint",
		},
		{
			key = "ending",
			entry = F.farewellDeck,
			fields = { F.farewellDeck, F.walkOff, F.credits, F.deepForest },
			step = S.ending,
			returnTo = "checkpoint",
		},
	},
	enter = enter,
	portal = portal,
	quest = quest,
	npc = {},
	reactor = {},
	item = item,
}

return act
