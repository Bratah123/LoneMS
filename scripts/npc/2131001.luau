--!strict
if not require("lib/luminous_auguries").npcTalk(npc, user) then
	require("lib/ellin_forest").talk(npc, user)
end
