--!strict
-- Maestra (9390220) in the Trading Post: voyages, receipts and travel

local kLithHarbor = 104000000

local choice = npc:askMenu("Welcome to the Trading Post. What brings you here?", {
	"Start a trade voyage",
	"Claim my voyage earnings",
	"Look at my ship",
	"Join a Merchant Union voyage",
	"Sail back to #m104000000#",
})

if choice == 0 then
	local refusal = user:openCommerce()
	if refusal then
		npc:sayOk(refusal)
	end
elseif choice == 1 then
	local receipt = user.voyageReceipt
	local refusal = user:claimVoyage()
	if refusal then
		npc:sayOk(refusal)
	elseif receipt then
		npc:sayOk(
			`Here are your earnings: #b{receipt.denaros}#k #t4310100#, #b{receipt.mesos}#k mesos and #b{receipt.exp}#k EXP.`
		)
	end
elseif choice == 2 then
	local refusal = user:openVessel()
	if refusal then
		npc:sayOk(refusal)
	end
elseif choice == 3 then
	if
		npc:askYesNo(
			`Merchant Union voyages sail from the dock with a party of three. You can start #b{user:merchantUnionStartsLeft()}#k more today. Head to the dock?`
		)
	then
		local refusal = user:enterMerchantUnionDock()
		if refusal then
			npc:sayOk(refusal)
		end
	end
elseif npc:askYesNo(`Shall I take you back to #b#m{kLithHarbor}##k?`) then
	user:warp(kLithHarbor)
end
