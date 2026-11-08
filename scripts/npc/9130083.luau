--!strict
-- Naoe Kanetsugu (9130083), Momijigaoka Entrance: the end of 57402
local story = require("lib/kanna_story")

if story.serve(npc, user) then
	return
end
npc:sayOk("Mouri is waiting for you inside the stronghold. Go on.")
