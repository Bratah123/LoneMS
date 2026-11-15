--!strict
-- Fountainhead Pillar (1033220), Fairy Fountain: the Shade's lost water, then the Mercedes memory
if require("lib/shade_maple").regiveSpeechItem(npc, user) then
	return
end
require("lib/mercedes_story").memory(npc, user, user:quest(24069))
