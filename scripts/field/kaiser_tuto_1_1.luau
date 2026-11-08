--!strict
-- Node 0 of East Pantheon (940001010): the first fight
local story = require("lib/kaiser_story")

story.stop(user)
story.think(user, {
	"There you are. Specters, this deep inside Pantheon...",
	"Turn back now, or fall where you stand!",
})
story.startBattle(user, field)
