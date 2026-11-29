--!strict
local core = require("lib/black_heaven_core")
local common = require("lib/black_heaven_act5_upper_common")
local entry = require("lib/black_heaven_act5_upper_entry")
local zone1 = require("lib/black_heaven_act5_upper_zone1")
local zone2 = require("lib/black_heaven_act5_upper_zone2")

local F = common.field
local S = common.step

local enter: { [string]: (User, Field) -> () } = {}
local portal: { [string]: (User, Portal) -> () } = {}
local npc: { [string]: (Npc, User) -> () } = {}
local quest: { [number]: core.QuestScripts } = {}

local function merge<T>(into: { [string]: T }, from: { [string]: T })
	for name, handler in from do
		assert(into[name] == nil, `black heaven act 5 upper handles {name} twice`)
		into[name] = handler
	end
end

local function mergeQuests(from: { [number]: core.QuestScripts })
	for id, scripts in from do
		assert(quest[id] == nil, `black heaven act 5 upper handles quest {id} twice`)
		quest[id] = scripts
	end
end

for _, piece in { entry, zone1, zone2 } do
	merge(enter, piece.enter)
	merge(portal, piece.portal)
	merge(npc, piece.npc)
	mergeQuests(piece.quest)
end

local part: core.Act = {
	number = common.number,
	chapters = {
		{
			key = "gate",
			entry = F.gate,
			fields = { F.gate, F.path1, F.path2, F.elevator },
			step = S.within,
			hooks = entry.hooks.gate,
		},
		{
			key = "zone1",
			entry = F.hub1,
			fields = {
				F.hub1,
				F.r1050,
				F.r1100,
				F.r1150,
				F.r1200,
				F.vent1250,
				F.r1300,
				F.r1350,
				F.r1400,
				F.vent1450,
				F.hidden1,
			},
			step = S.zone1,
			scaling = true,
			hooks = zone1.hooks.zone1,
		},
		{
			key = "zone2",
			entry = F.ride,
			checkpoint = F.hub2,
			fields = {
				F.ride,
				F.hub2,
				F.r2050,
				F.r2100,
				F.r2150,
				F.r2200,
				F.r2250,
				F.r2300,
				F.r2350,
				F.r2400,
				F.r2450,
				F.r2500,
				F.vent2550,
				F.r2600,
				F.r2650,
				F.vent2700,
				F.hidden2,
				F.r2800,
				F.r2900,
			},
			step = S.zone2,
			scaling = true,
			hooks = zone2.hooks.zone2,
		},
	},
	enter = enter,
	portal = portal,
	quest = quest,
	npc = npc,
	reactor = {},
	item = {},
}

return part
