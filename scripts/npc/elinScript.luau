--!strict
if user.fieldId == 300010410 then
	if npc:askYesNo("Will you enter the cave and confront Chao?") then require("lib/ellin_forest").enterChao(user) end
elseif user.fieldId == 300030300 then
	if npc:askYesNo("Will you enter the queen's chamber and confront Ephenia?") then require("lib/ellin_forest").enterEphenia(user) end
elseif user.fieldId == 300010420 then
	if npc:askYesNo("Will you leave Chao's cave?") then user:warp(300010410, "next00") end
elseif user.fieldId == 300030310 then
	if npc:askYesNo("Will you leave Ephenia's chamber?") then user:warp(300030300, "in00") end
end
