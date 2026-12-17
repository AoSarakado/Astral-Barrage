// Offline Unity editor script for the Unity_VFX project. See assets/vfx/SOURCE.md.
using System;
using System.IO;
using UnityEditor;
using UnityEditor.SceneManagement;
using UnityEngine;
using Object = UnityEngine.Object;

public static class ExportCombatVfx
{
    const int Cell = 192, Columns = 8, Frames = 16;
    const float Step = 1f / 120f;
    enum Clip { Bolt, Impact, Slash, Charge, Windup, Ember, Trail, Seal }

    // The order matches Clip in combat_vfx.cpp. Times are in simulation steps.
    static readonly (string prefab, int start, int stride, float span, string track)[] Clips =
    {
        ("Bullet_Second", 3, 4, 8.2f, "Core"),
        ("RadialBrust",   2, 4, 5.2f, null),
        ("SlashBurst",    1, 2, 11.4f, null),
        ("Charge",       22, 7, 10.2f, null),
        ("Charge",        9, 7, 10.2f, null),
        ("RadialBrust",   2, 4, 5.2f, null),
        ("Bullet_First",  3, 4, 6.9f, "Bullet"),
        ("MagicCircle",  14, 6, 2.6f, null)
    };

    public static void Export()
    {
        if (!Application.isBatchMode || SystemInfo.graphicsDeviceType == UnityEngine.Rendering.GraphicsDeviceType.Null)
            throw new InvalidOperationException("Use Unity batch mode with graphics enabled.");
        if (QualitySettings.activeColorSpace != ColorSpace.Linear)
            throw new InvalidOperationException("The VFX materials require a linear project.");

        EditorSceneManager.NewScene(NewSceneSetup.EmptyScene, NewSceneMode.Single);
        var camera = new GameObject("VFX camera").AddComponent<Camera>();
        camera.enabled = false;
        camera.orthographic = true;
        camera.aspect = 1f;
        camera.backgroundColor = Color.black;
        camera.clearFlags = CameraClearFlags.SolidColor;
        camera.allowHDR = true;
        camera.allowMSAA = false;
        camera.depthTextureMode = DepthTextureMode.Depth;
        camera.transform.rotation = Quaternion.Euler(90, 0, 0);

        var raw = new Texture2D(Columns * Cell, Clips.Length * Frames / Columns * Cell,
                                TextureFormat.RGB24, true);
        var previous = RenderTexture.active;
        var target = RenderTexture.GetTemporary(Cell, Cell, 24, RenderTextureFormat.ARGB32,
                                                RenderTextureReadWrite.sRGB);
        try
        {
            camera.targetTexture = target;
            for (int i = 0; i < Clips.Length; ++i) Capture(camera, raw, i);
            raw.Apply(true, false);
            string dir = Path.GetFullPath(Path.Combine(Application.dataPath, "../Exports"));
            Directory.CreateDirectory(dir);
            File.WriteAllBytes(Path.Combine(dir, "combat.png"), Bake(raw));
        }
        finally
        {
            camera.targetTexture = null;
            RenderTexture.active = previous;
            RenderTexture.ReleaseTemporary(target);
            Object.DestroyImmediate(raw);
            Object.DestroyImmediate(camera.gameObject);
        }
    }

    static void Capture(Camera camera, Texture2D raw, int index)
    {
        var clip = Clips[index];
        string path = $"Assets/VFX_All/PerFab/{clip.prefab}.prefab";
        var source = AssetDatabase.LoadAssetAtPath<GameObject>(path);
        if (!source) throw new FileNotFoundException(path);
        var effect = Object.Instantiate(source, Vector3.zero, Quaternion.Euler(0, 90, 0));
        effect.SetActive(true);
        var root = effect.GetComponent<ParticleSystem>();
        root.Stop(true, ParticleSystemStopBehavior.StopEmittingAndClear);
        uint seed = 7462;
        foreach (var system in effect.GetComponentsInChildren<ParticleSystem>(true))
        {
            system.useAutoRandomSeed = false;
            system.randomSeed = seed++;
        }

        ParticleSystem tracker = null;
        if (clip.track != null)
        {
            tracker = effect.transform.Find(clip.track)?.GetComponent<ParticleSystem>();
            if (!tracker || tracker.main.simulationSpace != ParticleSystemSimulationSpace.Local)
                throw new InvalidDataException($"Expected local emitter {path}/{clip.track}");
        }
        var particle = new ParticleSystem.Particle[1];
        camera.orthographicSize = clip.span * .5f;
        int step = 0;
        for (int frame = 0; frame < Frames; ++frame)
        {
            while (step < clip.start + clip.stride * frame)
            {
                root.Simulate(Step, true, step == 0, false);
                ++step;
            }
            var center = Vector3.zero;
            if (tracker)
            {
                if (tracker.GetParticles(particle) != 1)
                    throw new InvalidDataException($"Missing {clip.track} at step {step} in {path}");
                center = tracker.transform.TransformPoint(particle[0].position);
                center.x -= clip.span * (64f / Cell);
            }
            camera.transform.position = center - 100f * camera.transform.forward;
            camera.Render();
            RenderTexture.active = camera.targetTexture;
            int cell = index * Frames + frame;
            raw.ReadPixels(new Rect(0, 0, Cell, Cell), cell % Columns * Cell,
                           raw.height - (cell / Columns + 1) * Cell, false);
        }
        Object.DestroyImmediate(effect);
    }

    static Color Grade(Color c, Clip clip)
    {
        float v = c.maxColorComponent;
        switch (clip)
        {
            case Clip.Windup:
            case Clip.Ember:
            case Clip.Trail:
            case Clip.Seal:
                float warmth = clip == Clip.Windup ? .48f : clip == Clip.Trail ? .54f : .77f;
                return new Color(1.38f * v, v * (.21f + warmth * v), v * (.015f + .42f * v * v));
            case Clip.Impact:
                return new Color(.34f * c.b + .62f * c.r, .76f * c.g + .25f * c.b, 1.15f * v);
            case Clip.Charge:
                return new Color(.8f * c.r, .52f * c.g + .34f * c.b, 1.14f * c.b);
            default:
                return c;
        }
    }

    static byte[] Bake(Texture2D raw)
    {
        // Mip levels supply two radii of bloom. Store emitted light and backdrop opacity separately.
        int w = raw.width, h = raw.height;
        var colors = raw.GetPixels32();
        var atlas = new Texture2D(w, h, TextureFormat.RGBA32, false);
        var mid = Vector2.one * ((Cell - 1) * .5f);
        for (int y = 0; y < h; ++y)
        {
            var clip = (Clip)((h - 1 - y) / Cell * Columns / Frames);
            bool aura = clip == Clip.Charge || clip == Clip.Windup || clip == Clip.Seal;
            float density = aura ? .38f : clip == Clip.Bolt ? 1f : clip == Clip.Trail ? .86f : .75f;
            float glow = clip == Clip.Bolt ? .62f : clip == Clip.Trail ? .57f : .42f;
            for (int x = 0; x < w; ++x)
            {
                int i = y * w + x;
                Vector2 p = new Vector2(x % Cell, y % Cell) - mid;
                float radius = aura ? p.magnitude : Mathf.Max(Mathf.Abs(p.x), Mathf.Abs(p.y));
                float fade = Mathf.SmoothStep(0f, 1f, (92.5f - radius) / (aura ? 23f : 10f));
                float u = (x + .5f) / w, v = (y + .5f) / h;
                Color main = Grade(colors[i], clip);
                Color inner = Grade(raw.GetPixelBilinear(u, v, 2), clip);
                Color outer = Grade(raw.GetPixelBilinear(u, v, 4), clip);
                float peak = Mathf.Max(main.maxColorComponent, inner.maxColorComponent * .92f);
                Color light = main * (aura ? 1.13f : 1.02f) + inner * .23f + outer * glow;
                light.a = density * Mathf.SmoothStep(0f, 1f, peak * 3.5f);
                colors[i] = light * fade;
            }
        }
        atlas.SetPixels32(colors);
        atlas.Apply(false, false);
        byte[] png = atlas.EncodeToPNG();
        Object.DestroyImmediate(atlas);
        return png;
    }
}
