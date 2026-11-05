--!strict
-- Hiver's trap (931050700), portal east00: the room of the Lady of Mystery once the Henchmen are down (22611)
local story = require("lib/evan_story")

if user.field:mobCount() > 0 then
	user:message("Defeat the Black Wing Henchmen before you go on.")
	return
end
user:warp(story.field.mineTrapEnd, "west00")
