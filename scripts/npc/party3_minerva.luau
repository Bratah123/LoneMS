--!strict
-- Minerva the Goddess (2013002), Blessing of Goddess 920011300: her thanks and the way back to the Guest House
local orbisPq = require("lib/orbis_pq")

local choice = npc:askMenu(
	"Thank you so much, everyone. May your future hold nothing but greatness!",
	{ "Back to the Guest House" }
)
if choice == 0 then
	user:warp(orbisPq.field.guestHouse)
end
