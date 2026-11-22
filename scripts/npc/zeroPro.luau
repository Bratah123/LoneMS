--!strict
-- Dello (2400001): Zero's professions and class. The story is skipped
local mirrorWorld = require("lib/mirror_world")
local profession = require("lib/profession")

if not profession.delloTalk(npc, user) then
	mirrorWorld.storySkipped(npc)
end
