--!strict
local core = require("lib/black_heaven_core")
local common = require("lib/black_heaven_act5_lower_common")
local hold = require("lib/black_heaven_act5_lower_hold")
local d3 = require("lib/black_heaven_act5_lower_d3")
local lab = require("lib/black_heaven_act5_lower_lab")

local F = common.field
local S = common.step

local enter: { [string]: (User, Field) -> () } = {}
local portal: { [string]: (User, Portal) -> () } = {}
local npc: { [string]: (Npc, User) -> () } = {}
local reactor: { [string]: (User, Reactor) -> () } = {}
local quest: { [number]: core.QuestScripts } = {}

local function merge<T>(into: { [string]: T }, from: { [string]: T })
	for name, handler in from do
		assert(into[name] == nil, `black heaven act 5 lower handles {name} twice`)
		into[name] = handler
	end
end

local function mergeQuests(from: { [number]: core.QuestScripts })
	for id, scripts in from do
		assert(quest[id] == nil, `black heaven act 5 lower handles quest {id} twice`)
		quest[id] = scripts
	end
end

for _, piece in { hold, d3, lab } do
	merge(enter, piece.enter)
	merge(portal, piece.portal)
	merge(npc, piece.npc)
	merge(reactor, piece.reactor)
	mergeQuests(piece.quest)
end

local part: core.Act = {
	number = common.number,
	chapters = {
		{
			key = "trust",
			entry = F.deepHold,
			fields = { F.deepHold, F.roomOneFall, F.roomOne, F.roomOneOpen },
			step = S.trust,
		},
		{
			key = "hold1",
			entry = F.corridorTwo,
			fields = { F.corridorTwo, F.roomTwo, F.roomTwoChase, F.roomTwoHunt, F.roomTwoBack, F.roomTwoPuzzle, F.roomTwoDoor },
			step = S.trust,
			scaling = true,
			hooks = hold.hooks.rooms,
		},
		{
			key = "hold2",
			entry = F.corridorThree,
			fields = { F.corridorThree, F.roomThree, F.roomThreeHunt, F.roomThreeBack, F.roomThreePuzzle, F.roomThreeDoor },
			step = S.trust,
			scaling = true,
			hooks = hold.hooks.rooms,
		},
		{
			key = "hold3",
			entry = F.corridorFour,
			fields = { F.corridorFour, F.trap, F.siegeOne, F.caughtOne, F.siegeTwo, F.caughtTwo, F.rescue },
			step = S.trust,
			scaling = true,
			hooks = hold.hooks.siege,
		},
		{
			key = "d3a",
			entry = F.d3FirstHub,
			fields = { F.d3FirstHub, F.d3FirstLift, F.d3Climb, F.d3Steps, F.d3Drop, F.d3FirstSecret },
			step = S.d3First,
			scaling = true,
			hooks = d3.hooks.courses,
		},
		{
			key = "d3b",
			entry = F.d3SecondHub,
			fields = { F.d3SecondHub, F.d3SecondLift, F.d3Run, F.d3Crack, F.d3Fan, F.d3Stairs, F.d3SecondSecret },
			step = S.d3Second,
			hooks = d3.hooks.courses,
		},
		{
			key = "d3c",
			entry = F.d1ThirdHub,
			fields = { F.d1ThirdHub, F.d1ThirdSpare, F.glassOne, F.glassTwo, F.glassThree, F.hangar, F.drive },
			step = S.d1Third,
			scaling = true,
			hooks = d3.hooks.courses,
		},
		{
			key = "d7",
			entry = F.d7Lift,
			checkpoint = F.d7Hub,
			fields = { F.d7Lift, F.d7Hub, F.cargoOne, F.leverRoom, F.cargoTwo, F.claudineRoom, F.athenaRoom, F.cargoThree },
			step = S.clear,
			scaling = true,
			hooks = lab.hooks.cargo,
		},
		{
			key = "lab",
			entry = F.gasCorridor,
			fields = { F.gasCorridor, F.lab, F.labDark, F.memory, F.labAfter },
			step = S.clear,
		},
		{
			key = "lablift",
			entry = F.elevatorDeck,
			fields = { F.elevatorDeck, F.elevator, F.coreTop },
			step = S.clear,
			hooks = lab.hooks.ride,
		},
	},
	enter = enter,
	portal = portal,
	quest = quest,
	npc = npc,
	reactor = reactor,
	item = {},
}

return part
