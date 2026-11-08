--!strict
-- Cygnus (1101000), Ereve: the end of 57427
local story = require("lib/kanna_story")

if story.serve(npc, user) then
	return
end
npc:sayOk("Welcome to Ereve. May the light of the Cygnus Knights guide you.")
