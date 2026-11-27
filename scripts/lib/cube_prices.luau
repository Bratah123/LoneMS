--!strict
-- Cube prices in Cash, sold by Lilin and charged per roll by the Theme Park Owner
local cubePrices = {}

export type Offer = { id: number, price: number }

cubePrices.offers = {
	{ id = 2710000, price = 1500 }, -- Occult Cube
	{ id = 2710002, price = 3000 }, -- Master Craftsman's Cube
	{ id = 5062001, price = 3750 }, -- Premium Miracle Cube
	{ id = 5062009, price = 11000 }, -- Red Cube
	{ id = 5062005, price = 20000 }, -- Enlightening Miracle Cube
	{ id = 5062006, price = 30000 }, -- Platinum Miracle Cube
	{ id = 5062500, price = 30000 }, -- Bonus Potential Cube
	{ id = 5062010, price = 40000 }, -- Black Cube
} :: { Offer }

function cubePrices.of(id: number): number?
	for _, offer in cubePrices.offers do
		if offer.id == id then
			return offer.price
		end
	end
	return nil
end

return cubePrices
