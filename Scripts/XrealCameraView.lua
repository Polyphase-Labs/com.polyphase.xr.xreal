-- Shows the glasses' camera on the Quad widget this is attached to.
--
-- The picture is the small greyscale one from the glasses' tracking camera (504x378), which
-- needs the XREAL Eye attached. The glasses only send it while they are in their own Anchor
-- mode. The Quad stays as it was until a picture arrives.

XrealCameraView = {}

function XrealCameraView:Start()
    self.shown = false
    if Xreal ~= nil then
        Xreal.StartCamera()
    end
end

function XrealCameraView:Tick(deltaTime)
    if Xreal == nil or self.shown then
        return
    end

    -- The texture does not exist until the first frame has arrived. After that the same
    -- texture is updated in place, so it only has to be handed over once.
    local texture = Xreal.GetCameraTexture()
    if texture ~= nil then
        self:SetTexture(texture)
        self.shown = true
    end
end

function XrealCameraView:Stop()
    if Xreal ~= nil then
        Xreal.StopCamera()
    end
end
