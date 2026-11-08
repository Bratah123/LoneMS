--!strict
-- Node 0 of 940000060: Velderoth comes in second, 25729 ends
local direction = require("lib/direction")
local kaiser = require("lib/kaiser")
local pantheon = require("lib/kaiser_pantheon")

-- By the west door (x -376) on the floor at y 29
local velderothX, velderothY = -300, 29

user:forcedInput("none")
local race = user:quest(pantheon.quest.competingForResources)
if race.state == pantheon.kStarted and race:canComplete() then
	pantheon.sceneNpc(field, kaiser.npc.velderoth2, velderothX, velderothY)
	pantheon.finish(user:speaker(kaiser.npc.velderoth2), race, true)
end
direction.finish(user)
user:warp(pantheon.field.heliseumHideout)
