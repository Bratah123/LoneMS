--!strict
-- east00 of 930000000/100/200 outside a party quest run: return to Spiegelmann's Guest House
if user.partyQuest ~= nil then
	return
end
user:warp(require("lib/poison_haze").field.guestHouse)
