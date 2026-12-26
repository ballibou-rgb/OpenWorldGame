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


def _color(text):
    return torch.tensor([int(text[i:i + 2], 16) / 255 for i in (0, 2, 4)]).view(1, 1, 3)


def _tile(image, height, width, size=512):
    """Material verkleinern und so oft wiederholen, bis die Flaeche gefuellt ist"""
    small = F.interpolate(image[:1, ..., :3].cpu().float().movedim(-1, 1), size=(size, size), mode="area")[0].movedim(0, -1)
    return small.repeat(-(-height // size), -(-width // size), 1)[:height, :width]


class OWGPart:
    """Rahmen, Knopf oder Leiste aus zwei Materialien. Ecken und Raender sind immer gleich, deshalb laesst sich das
    Ergebnis in Unreal als Box-Brush dehnen. Ohne Fuellung bleibt die Mitte durchsichtig."""

    @classmethod
    def INPUT_TYPES(cls):
        size = {"default": 256, "min": 16, "max": 2048}
        return {"required": {
            "rim": ("IMAGE",), "width": ("INT", size), "height": ("INT", size),
            "radius": ("INT", {"default": 12, "min": 0, "max": 1024}),
            "brightness": ("FLOAT", {"default": 1.0, "min": 0.0, "max": 4.0, "step": 0.05}),
            "tint": ("STRING", {"default": "FFFFFF"}),
            "tint_strength": ("FLOAT", {"default": 0.0, "min": 0.0, "max": 1.0, "step": 0.05}),
            "glow": ("STRING", {"default": ""}),
            "pressed": ("BOOLEAN", {"default": False}),
            "rivets": ("BOOLEAN", {"default": False}),
            "rim_width": ("INT", {"default": 12, "min": 0, "max": 256}),
        }, "optional": {"fill": ("IMAGE",)}}

    RETURN_TYPES = ("IMAGE",)
    FUNCTION = "build"
    CATEGORY = "OWG"

    def build(self, rim, width, height, radius, brightness, tint, tint_strength, glow, pressed, rivets, rim_width, fill=None):
        margin = 8.0 if glow else 1.0
        y, x = torch.meshgrid(torch.arange(height) + 0.5 - height / 2, torch.arange(width) + 0.5 - width / 2, indexing="ij")
        half_x, half_y = width / 2 - margin, height / 2 - margin
        radius = min(radius, half_x, half_y)

        # Abstand zum abgerundeten Rand, innen negativ. gx und gy zeigen nach aussen.
        qx, qy = x.abs() - half_x + radius, y.abs() - half_y + radius
        corner = torch.hypot(qx.clamp(min=0), qy.clamp(min=0))
        dist = corner + torch.maximum(qx, qy).clamp(max=0) - radius
        in_corner = (qx > 0) & (qy > 0)
        gx = torch.where(in_corner, qx / corner.clamp(min=1e-4), (qx >= qy).float()) * x.sign()
        gy = torch.where(in_corner, qy / corner.clamp(min=1e-4), (qx < qy).float()) * y.sign()
        light = -(0.6 * gx + 0.8 * gy) * (-1 if pressed else 1)

        color = torch.zeros(height, width, 3)
        alpha = torch.zeros(height, width)
        inside = (0.5 - dist).clamp(0, 1)
        if fill is not None:
            shade = 1 - 0.55 * torch.exp((dist + rim_width).clamp(max=0) / 14)
            if pressed:
                shade = shade * (1 - 0.3 * torch.exp(-(y + half_y - rim_width).clamp(min=0) / 18))
            color, alpha = _tile(fill, height, width) * shade[..., None], inside
        if rim_width:
            depth = (-dist / rim_width).clamp(0, 1)
            shade = 1 + 0.75 * torch.cos(torch.pi * depth) * light
            # Dunkle Kanten trennen den Rahmen von Fuellung und Hintergrund.
            shade = shade * (0.35 + 0.65 * (torch.minimum(depth, 1 - depth) * rim_width / 2).clamp(0, 1))
            mask = inside * (dist + rim_width + 0.5).clamp(0, 1)
            metal = _tile(rim, height, width, 256)
            if rivets:
                size = rim_width * 0.36
                offset = max(rim_width / 2, radius * 0.3 + rim_width * 0.35)
                rx, ry = x.abs() - half_x + offset, y.abs() - half_y + offset
                away = torch.hypot(rx, ry)
                bump = (rx * x.sign() * -0.6 + ry * y.sign() * -0.8) / size
                rivet = (size + 0.5 - away).clamp(0, 1)
                ring = (size * 1.35 + 0.5 - away).clamp(0, 1)
                shade = shade * (1 - 0.6 * ring) * (1 - rivet) + (1.25 + 0.7 * bump) * rivet
                mask = torch.maximum(mask, ring)
            color = color * (1 - mask[..., None]) + metal * shade[..., None] * mask[..., None]
            alpha = torch.maximum(alpha, mask)

        if tint_strength:
            gray = (color * torch.tensor([0.2126, 0.7152, 0.0722])).sum(-1, keepdim=True)
            level = (gray / gray[alpha > 0.5].mean().clamp(min=1e-3)).clamp(0, 2.5)
            color = color * (1 - tint_strength) + level * _color(tint) * tint_strength
        color = (color * brightness).clamp(0, 1)
        if glow:
            halo = torch.exp(-dist.clamp(min=0) / 3) * (1 - alpha) * (-dist / margin + 1).clamp(0, 1)
            color = torch.where((alpha > 0)[..., None], color * alpha[..., None] + _color(glow) * (1 - alpha[..., None]), _color(glow))
            alpha = alpha + halo * (dist > 0)
        elif fill is None or rim_width == 0:
            color = torch.where((alpha > 0)[..., None], color, torch.zeros(3))
        return (torch.cat((color, alpha.clamp(0, 1)[..., None]), -1)[None],)


class OWGCutout:
    """Entfernt den Hintergrund: mit Maske genau nach ihr, sonst einen einfarbigen vom Rand her. Schneidet zu und verkleinert. Dunkle Stellen im Motiv bleiben."""

    @classmethod
    def INPUT_TYPES(cls):
        return {"required": {
            "image": ("IMAGE",), "size": ("INT", {"default": 256, "min": 16, "max": 2048}),
            "tolerance": ("FLOAT", {"default": 0.12, "min": 0.01, "max": 1.0, "step": 0.01}),
        }, "optional": {"mask": ("MASK",)}}

    RETURN_TYPES = ("IMAGE",)
    FUNCTION = "cut"
    CATEGORY = "OWG"

    def cut(self, image, size, tolerance=0.12, mask=None):
        rgb = image[:1, ..., :3].cpu().float().movedim(-1, 1)
        if mask is None:
            alpha = self.find(rgb, tolerance)
        else:
            alpha = F.interpolate(mask[:1].cpu().float()[None], size=rgb.shape[-2:], mode="bilinear")
        return self.crop(rgb, alpha, size)

    @staticmethod
    def find(rgb, tolerance):
        edge = torch.cat((rgb[0, :, 0], rgb[0, :, -1], rgb[0, :, :, 0], rgb[0, :, :, -1]), 1)
        background = edge.median(1).values.view(1, 3, 1, 1)
        similar = ((rgb - background).abs().amax(1, keepdim=True) < tolerance).float()

        # Vom Rand aus ueber aehnliche Bildpunkte wachsen, bis sich nichts mehr aendert
        outside = torch.zeros_like(similar)
        outside[..., 0, :] = outside[..., -1, :] = outside[..., 0] = outside[..., -1] = 1
        outside *= similar
        while True:
            grown = F.max_pool2d(outside, 3, 1, 1) * similar
            if torch.equal(grown, outside):
                break
            outside = grown
        alpha = 1 - outside
        if alpha.mean() < 0.005:
            raise ValueError("Kein Motiv gefunden, das Bild ist fast leer.")
        return F.avg_pool2d(F.pad(-F.max_pool2d(-alpha, 3, 1, 1), (1, 1, 1, 1), mode="replicate"), 3, 1)

    @staticmethod
    def crop(rgb, alpha, size):
        rows, columns = (alpha[0, 0] > 0.5).any(1).nonzero(), (alpha[0, 0] > 0.5).any(0).nonzero()
        if len(rows) == 0:
            raise ValueError("Kein Motiv gefunden, das Bild ist fast leer.")
        top, bottom, left, right = int(rows[0]), int(rows[-1]) + 1, int(columns[0]), int(columns[-1]) + 1
        side = int(max(bottom - top, right - left) * 1.12)
        pad_x, pad_y = side - (right - left), side - (bottom - top)
        # Mit Deckkraft malnehmen, damit beim Verkleinern kein dunkler Saum entsteht
        cut = torch.cat((rgb * alpha, alpha), 1)[..., top:bottom, left:right]
        cut = F.pad(cut, (pad_x // 2, pad_x - pad_x // 2, pad_y // 2, pad_y - pad_y // 2))
        cut = F.interpolate(cut, size=(size, size), mode="area")
        alpha = cut[:, 3:]
        return (torch.cat((cut[:, :3] / alpha.clamp(min=1e-4), alpha), 1).clamp(0, 1).movedim(1, -1),)


NODE_CLASS_MAPPINGS = {"OWGSeamlessModel": OWGSeamlessModel, "OWGNormalMap": OWGNormalMap, "OWGPart": OWGPart,
                       "OWGCutout": OWGCutout}
NODE_DISPLAY_NAME_MAPPINGS = {"OWGSeamlessModel": "OWG nahtlos (SDXL)", "OWGNormalMap": "OWG Normal-Map",
                              "OWGPart": "OWG Rahmen und Knopf", "OWGCutout": "OWG Symbol freistellen"}
