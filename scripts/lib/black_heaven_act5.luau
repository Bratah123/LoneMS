--!strict
local core = require("lib/black_heaven_core")
local upper = require("lib/black_heaven_act5_upper")
local lower = require("lib/black_heaven_act5_lower")

local function merged<T>(first: { [T]: any }?, second: { [T]: any }?): { [T]: any }
	local out: { [T]: any } = {}
	local empty: { [T]: any } = {}
	for key, value in pairs(first or empty) do
		out[key] = value
	end
	for key, value in pairs(second or empty) do
		assert(out[key] == nil, `black heaven act 5 defines {tostring(key)} twice`)
		out[key] = value
	end
	return out
end

local chapters: { core.Chapter } = {}
for _, chapter in upper.chapters do
	table.insert(chapters, chapter)
end
for _, chapter in lower.chapters do
	table.insert(chapters, chapter)
end

local act: core.Act = {
	number = 5,
	chapters = chapters,
	enter = merged(upper.enter, lower.enter),
	portal = merged(upper.portal, lower.portal),
	quest = merged(upper.quest, lower.quest),
	npc = merged(upper.npc, lower.npc),
	reactor = merged(upper.reactor, lower.reactor),
	item = merged(upper.item, lower.item),
}

return act
