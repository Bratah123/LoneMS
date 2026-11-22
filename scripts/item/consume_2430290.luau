--!strict
-- Old Envelope (2430290), Item.wz spec script consume_2430290: one of Spiegelmann's old pictures
local kPictures = { 4350000, 4350001, 4350002 }

-- Item.wz marks them only, so a picture the user holds is never rolled
local missing: { number } = {}
for _, picture in kPictures do
	if not user:hasItem(picture) then
		table.insert(missing, picture)
	end
end
if #missing == 0 then
	npc:sayOk("You already have every picture this envelope could hold. You keep it sealed.")
	return
end
local picture = missing[math.random(1, #missing)]
if not user:exchange({ [item.id] = -1, [picture] = 1 }) then
	npc:sayOk("Please make room in your Etc inventory first. The envelope stays sealed.")
	return
end
npc:sayOk(`You open the envelope and find #b#t{picture}##k inside.`)
