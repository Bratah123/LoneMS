--!strict
local core = require("lib/black_heaven_core")
local common = require("lib/black_heaven_act3_common")
local lumiere = require("lib/black_heaven_act3_lumiere")
local skies = require("lib/black_heaven_act3_skies")
local aftermath = require("lib/black_heaven_act3_aftermath")

local F = common.field
local S = common.step

local enter: { [string]: (User, Field) -> () } = {}
local portal: { [string]: (User, Portal) -> () } = {}
local quest: { [number]: core.QuestScripts } = {}

local function merge<T>(into: { [string]: T }, from: { [string]: T })
	for name, handler in from do
		assert(into[name] == nil, `black heaven act 3 handles {name} twice`)
		into[name] = handler
	end
end

local function mergeQuests(from: { [number]: core.QuestScripts })
	for id, scripts in from do
		assert(quest[id] == nil, `black heaven act 3 handles quest {id} twice`)
		quest[id] = scripts
	end
end

merge(enter, lumiere.enter)
merge(enter, skies.enter)
merge(enter, aftermath.enter)
merge(portal, lumiere.portal)
merge(portal, skies.portal)
merge(portal, aftermath.portal)
mergeQuests(lumiere.quest)
mergeQuests(skies.quest)

local act: core.Act = {
	number = common.number,
	chapters = {
		{
			key = "opening",
			entry = F.night,
			fields = { F.night, F.dawn, F.briefing, F.attack },
			step = S.danger,
		},
		{
			key = "attack",
			entry = F.waistDeck,
			checkpoint = F.waistDeck,
			fields = {
				F.conference,
				F.mainDeck,
				F.waistDeck,
				F.hallway,
				F.bedroomOne,
				F.quietHall,
				F.breach,
				F.crowd,
				F.bedroomTwo,
				F.bedroomThree,
				F.prison,
				F.emptyCell,
				F.pilothouse,
			},
			step = S.danger,
			scaling = true,
			returnTo = "checkpoint",
			hooks = lumiere.hooks.attack,
		},
		{
			key = "hangar",
			entry = F.corner,
			checkpoint = F.corner,
			fields = {
				F.hangarDeck,
				F.aboveDeckOne,
				F.aboveDeckTwo,
				F.aboveDeckThree,
				F.corner,
				F.takeoff,
				F.shooter,
				F.forceField,
				F.rescueFlight,
				F.lastWords,
				F.coreRoom,
				F.hoursLater,
			},
			step = S.mechanic,
			scaling = true,
			hooks = (skies.hooks.hangar :: any) :: core.Hooks,
		},
		{
			key = "aftermath",
			entry = F.aboveDeckNight,
			fields = { F.aboveDeckNight, F.quarrel, F.hearing, F.farewell, F.smallShip },
			step = S.cleared,
			hooks = aftermath.hooks.aftermath,
		},
	},
	enter = enter,
	portal = portal,
	quest = quest,
}

return act
