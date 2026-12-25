"""ComfyUI-Zusatzmodul fuer OpenWorldGame. Einbinden: siehe Docs/COMFYUI.md"""
import torch
import torch.nn.functional as F


class OWGSeamlessModel:
    """SDXL rechnet am Bildrand mit der gegenueberliegenden Seite weiter. Dazu passt das eingebaute SeamlessTilingVAE."""

    @classmethod
    def INPUT_TYPES(cls):
        return {"required": {"model": ("MODEL",)}}

    RETURN_TYPES = ("MODEL",)
    FUNCTION = "patch"
    CATEGORY = "OWG"

    def patch(self, model):
        patched = model.clone()
        convs = [m for m in patched.model.diffusion_model.modules() if isinstance(m, torch.nn.Conv2d)]
        if not convs:
            raise ValueError("Dieses Modell hat keine Conv2d-Schichten. Fuer Texturen wird SDXL gebraucht.")

        def wrapper(apply_model, params):
            # Nur waehrend des Aufrufs umstellen, denn andere Ablaeufe benutzen dieselben Schichten.
            before = [conv.padding_mode for conv in convs]
            try:
                for conv in convs:
                    conv.padding_mode = "circular"
                return apply_model(params["input"], params["timestep"], **params["c"])
            finally:
                for conv, mode in zip(convs, before):
                    conv.padding_mode = mode

        patched.set_model_unet_function_wrapper(wrapper)
        return (patched,)


class OWGNormalMap:
    """Schaetzt die Oberflaeche aus der Helligkeit. Ergebnis ist eine kachelbare Normal-Map im DirectX-Format von Unreal."""

    @classmethod
    def INPUT_TYPES(cls):
        return {"required": {
            "image": ("IMAGE",),
            "strength": ("FLOAT", {"default": 4.0, "min": 0.0, "max": 50.0, "step": 0.1}),
        }}

    RETURN_TYPES = ("IMAGE",)
    FUNCTION = "convert"
    CATEGORY = "OWG"

    def convert(self, image, strength):
        weights = torch.tensor([0.2126, 0.7152, 0.0722], dtype=image.dtype, device=image.device)
        height = (image[..., :3] * weights).sum(-1, keepdim=True).movedim(-1, 1)
        smooth = torch.tensor([1.0, 4.0, 6.0, 4.0, 1.0], dtype=image.dtype, device=image.device) / 16
        height = F.conv2d(F.pad(height, (2, 2, 2, 2), mode="circular"), torch.outer(smooth, smooth)[None, None])
        dx = (torch.roll(height, -1, 3) - torch.roll(height, 1, 3)) / 2
        dy = (torch.roll(height, -1, 2) - torch.roll(height, 1, 2)) / 2
        normal = torch.cat((-dx * strength, -dy * strength, torch.ones_like(height)), 1)
        return (F.normalize(normal, dim=1).movedim(1, -1) * 0.5 + 0.5,)


NODE_CLASS_MAPPINGS = {"OWGSeamlessModel": OWGSeamlessModel, "OWGNormalMap": OWGNormalMap}
NODE_DISPLAY_NAME_MAPPINGS = {"OWGSeamlessModel": "OWG nahtlos (SDXL)", "OWGNormalMap": "OWG Normal-Map"}
