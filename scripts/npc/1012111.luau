--!strict
-- Bruce (1012111), Golem's Temple Entrance: the Shade's lost Maple Map, then the Mercedes chain
if require("lib/shade_maple").regiveSpeechItem(npc, user) then
	return
end
require("lib/mercedes_story").npcTalk(npc, user)
