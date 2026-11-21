--!strict
-- Fear Amplifier (2540007), Tower of Oz 30F: resets the Cowardly Lion's courage, once a minute
local kCowardlyLion = 9309200
-- kFearAmplifierSignal in the Lion's behavior
local kFearAmplifierSignal = 1

local field = user.field
if field:mobCount(kCowardlyLion) == 0 then
	npc:sayOk("The Fear Amplifier hums quietly. There is no one here to frighten.")
	return
end

if not npc:askYesNo("The Fear Amplifier is humming. Turn it on and frighten the #bCowardly Lion#k out of his courage?\r\n\r\n#rIt needs a minute to recharge after each use.#k") then
	return
end

if field:signalMob(kCowardlyLion, kFearAmplifierSignal) then
	npc:sayOk("A terrible noise fills the floor. If the amplifier was charged, the #bCowardly Lion#k has lost his nerve.")
else
	npc:sayOk("The Fear Amplifier sputters and goes quiet.")
end
