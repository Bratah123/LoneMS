--!strict
-- The Great Gachapierrot (9201238). Opens the Gachapon window on held tickets

-- The tickets of the window's tabs 0 to 4, which it lists by itself
local kTabTickets = { 5220000, 5220023, 5220098, 5220097, 5220099 }
local kPowergachaTicket = 5220100
local kPowergachaTab = 5

local holdsTabTicket = false
for _, ticket in kTabTickets do
	if user:itemCount(ticket) > 0 then
		holdsTabTicket = true
		break
	end
end
local holdsPowergacha = user:itemCount(kPowergachaTicket) > 0

if not holdsTabTicket and not holdsPowergacha then
	npc:sayOk("Got any Gachapon Tickets? Give 'em here!")
	return
end

if holdsTabTicket and holdsPowergacha then
	local choice = npc:askMenu("Which Gachapon would you like to try?", {
		"Gachapon",
		`#t{kPowergachaTicket}#`,
	})
	if choice == 1 then
		npc:openGachapon(kPowergachaTab)
	else
		npc:openGachapon()
	end
elseif holdsPowergacha then
	npc:openGachapon(kPowergachaTab)
else
	npc:openGachapon()
end
