--!strict
-- Heliseum Outskirts (940001110 and copies): the Specters' trap
local story = require("lib/kaiser_story")

story.enter(user, field)
story.teachGigasWave(user)
if story.firstTime(user, "trap") then
	story.begin(user)
	story.think(user, {
		"What?! They were waiting for me... This is a trap!",
	})
end
story.startBattle(user, field)
