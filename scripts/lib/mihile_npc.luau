--!strict
-- The Mihile branches of the shared NPCs: advancement, story, exam entry, temple
local advancement = require("lib/mihile_advancement")
local story = require("lib/mihile_story")
local temple = require("lib/mihile_temple")

local npcs = {}

function npcs.talk(npc: Npc, user: User): boolean
	if advancement.npcTalk(npc, user) then
		return true
	end
	story.takeDeclined(user)
	if story.npcTalk(npc, user) then
		return true
	end
	local declined = story.takeDeclined(user)
	if advancement.npcRemind(npc, user) or temple.npcTalk(npc, user) then
		return true
	end
	return declined
end

return npcs
