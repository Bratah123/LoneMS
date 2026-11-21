--!strict
-- Broken Box Piece (2432468), Item.wz spec script consume_2432468: 10 pieces make a Hidden Ring Box
local kPiecesPerBox = 10
local kHiddenRingBox = 2028273

if user:itemCount(item.id) < kPiecesPerBox then
	npc:sayOk(
		"Gather #b"
			.. kPiecesPerBox
			.. " #t"
			.. item.id
			.. "##k to piece together a #b#t"
			.. kHiddenRingBox
			.. "##k."
	)
	return
end
if not user:exchange({ [item.id] = -kPiecesPerBox, [kHiddenRingBox] = 1 }) then
	npc:sayOk("Make room in your Use inventory first.")
	return
end
npc:sayOk("The pieces fit together into a #b#t" .. kHiddenRingBox .. "##k.")
