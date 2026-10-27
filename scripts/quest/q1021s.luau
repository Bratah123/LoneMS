--!strict
-- Roger's Apple (1021), start script

if quest.state ~= 0 then
	npc:sayOk("You already know what to do with that apple.")
	return
end

npc:sayNext(`Hey, #b{user.name}#k! Have you ever used a potion before?`)
if not npc:askAccept(`Then let me teach you. Will you take on #b{quest.name}#k?`) then
	npc:sayOk("Come back when you are ready to learn.")
	return
end
npc:sayOk("Eat the apple I gave you and come back to me.")
