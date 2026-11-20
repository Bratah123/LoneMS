--!strict
-- Maestra (9390253) at the Merchant Union dock

local kTradingPost = 865000001

local choice = npc:askMenu("The Merchant Union fleet sails from here.", {
	"Start the Merchant Union voyage",
	"Return to the Trading Post",
})

if choice == 0 then
	if not user.partyLeader then
		npc:sayOk("Only the leader of a party of three can start the voyage.")
		return
	end
	if
		npc:askYesNo(
			`Your party can start #b{user:merchantUnionStartsLeft()}#k more voyages today. Set sail now?`
		)
	then
		local refusal = user:startMerchantUnionVoyage()
		if refusal then
			npc:sayOk(refusal)
		end
	end
elseif npc:askYesNo(`Go back to #b#m{kTradingPost}##k?`) then
	user:warp(kTradingPost)
end
