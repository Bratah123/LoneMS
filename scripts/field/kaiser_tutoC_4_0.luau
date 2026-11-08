--!strict
-- Pantheon Clinic (940001240): the walk from the bed to Kylan
local kaiser = require("lib/kaiser")
local story = require("lib/kaiser_story")

-- Left of node 0 (-272, 52), on the clinic floor
local kylanX, kylanY = -380, 64

story.enter(user, field)
story.spawnNpc(field, kaiser.npc.kylan, kylanX, kylanY)
if not story.firstTime(user, "clinic") then
	story.finishTutorial(user)
end
story.begin(user)
story.think(user, {
	"(Where... am I? This looks like the #bPantheon Clinic#k.)",
})
user:forcedInput("left")
