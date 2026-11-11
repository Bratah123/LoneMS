if require("lib/mercedes").isMercedes(user) and user:quest(24058).state == 1 and not user:hasItem(4032963) then
    if user:exchange({ [4032963] = 1 }) then
        npc:sayOk("You found the Picture Book of Ancient Monsters. Winston will be delighted to study it.")
    else
        npc:sayOk("Make room in your Etc inventory for the book.")
    end
    return
end
npc:sayOk("Elluel is the home of the Elves. The Elf's Harp in the Royal Chamber calls the Great Spirit. The fountain remembers our past.")
