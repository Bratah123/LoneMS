--!strict
-- Mai (12100), Entrance to Adventurer Training Center (4000021), also opened
-- by the portal in00 (talkToMai)
local island = require("lib/maple_island")

local choices: { string } = {}
for _, field in island.field.trainingCenters do
	table.insert(choices, `#m{field}#`)
end
local choice = npc:askMenu("First, focus on the basics! Second, focus on the basics! Third, be my friend!", choices)
user:warp(island.field.trainingCenters[choice + 1], 0)
