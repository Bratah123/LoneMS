--!strict
-- Map.wz onFirstUserEnter of the Crimson Sky stages and the Resurrection Site (240080040)
local dragonRider = require("lib/dragon_rider")

if field.id == dragonRider.field.skyRevive then
	user:message("Take the portal to fly back to your party's stage.")
elseif field.id == dragonRider.field.sky1 then
	user:message("A barrier of the Crimson Sky burns anyone who falls to the bottom of the sky.")
end
