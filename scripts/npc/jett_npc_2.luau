--!strict
-- Gal (9201272), Spaceship Cockpit (620000000): the ride back down, since the cockpit has no exit portal
local jett = require("lib/jett")

if npc:askYesNo(`Heading back down to Maple World? I can drop you off at #b#m{jett.field.nautilusHarbor}##k.`) then
	user:warp(jett.field.nautilusHarbor)
end
npc:sayOk("The ship's not going anywhere. Come back whenever you like.")
