--!strict
-- Maple World Portal (2400025) on the Subspace Bridge (320000100): a Maple World town
local mirrorWorld = require("lib/mirror_world")

local choices: { string } = {}
for _, town in mirrorWorld.mapleTowns do
	table.insert(choices, `#m{town}#`)
end
local choice = npc:askMenu("This portal opens onto Maple World. Where do you want to go?", choices)
user:warp(mirrorWorld.mapleTowns[choice + 1])
