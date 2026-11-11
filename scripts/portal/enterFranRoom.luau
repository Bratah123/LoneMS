if require("lib/mercedes").isMercedes(user) and user:quest(24088).state == 1 then
    user:createInstance("mercedes_puppet", 931040000)
end
user:message("The Puppeteer's door is locked.")
