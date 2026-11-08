--!strict
-- East Pantheon (940001010 and copies): the walk to node 0, or the fight
local story = require("lib/kaiser_story")

story.enter(user, field)
story.teachGigasWave(user)
if story.firstTime(user, "eastPantheon") then
	story.begin(user)
	user:forcedInput("left")
else
	story.startBattle(user, field)
end
