--!strict
-- Neglected Rocky Mountain (931000021): J drives Schiller off, and TalkJ moves the client to 931000030
local resistance = require("lib/resistance")

if not user:showReservedEffect("Effect/Direction4.img/Resistance/TalkJ") then
	user:warp(resistance.field.behindTheMine)
end
