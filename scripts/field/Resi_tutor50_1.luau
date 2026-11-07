--!strict
-- Suspicious Laboratory (931000013): the vat's glass breaks in front of Vita
local resistance = require("lib/resistance")

if resistance.inTutorial(user) then
	user:showReservedEffect("Effect/Direction4.img/Resistance/BreakGlass")
end
