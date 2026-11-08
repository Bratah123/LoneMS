--!strict
-- East Pantheon (940001050): more Specters pour in, the second fight
local story = require("lib/kaiser_story")

story.enter(user, field)
story.teachGigasWave(user)
if story.firstTime(user, "eastPantheon2") then
	story.begin(user)
	story.think(user, {
		"(More of them... They keep coming. Where are they coming from?)",
	})
end
story.startBattle(user, field)
