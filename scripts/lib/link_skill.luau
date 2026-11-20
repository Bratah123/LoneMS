--!strict

local linkSkill = {}

function linkSkill.teach(npc: Npc, quest: Quest, skillName: string)
	if not npc:askAccept(`Unlock #b{skillName}#k for sharing? You can then open #bLink Manager#k in your beginner skills and choose another character in this world.`) then
		return
	end
	if quest:start() and quest:complete() then
		npc:sayOk(`You can now give #b{skillName}#k through Link Manager.`)
	end
end

return linkSkill
