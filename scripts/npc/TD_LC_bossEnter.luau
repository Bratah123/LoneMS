--!strict
if user.fieldId >= 211061100 and user.fieldId <= 211061109 then
	if npc:askYesNo("Return to the Fifth Tower?") then user:warp(211061000, "east00") end
elseif npc:askYesNo("Enter Ani's prison?") then
	require("lib/lion_castle_investigation").enterPrison(user)
end
