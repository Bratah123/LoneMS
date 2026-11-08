--!strict
-- East Sanctum (940001210): the new Kaiser's fight with the intruders
local story = require("lib/kaiser_story")

story.enter(user, field)
if story.firstTime(user, "intruders") then
	story.begin(user)
	story.think(user, {
		"Intruders in the sanctum! I don't know who you are, but you're not getting any further!",
	})
end
story.startBattle(user, field)
