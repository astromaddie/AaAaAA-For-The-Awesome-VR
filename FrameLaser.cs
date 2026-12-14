using UnityEngine;
using System.Runtime.InteropServices;

public static class FrameLaser
{
    [DllImport("OculusPlugin", CallingConvention = CallingConvention.Cdecl)]
    static extern int FrameAim(out Vector3 origin, out Vector3 direction);

    static Transform panel, tracking;
    static GUITexture cursor;
    static Color saved;
    static LineRenderer beam;
    static Transform dot;
    static Material ink;
    static Mesh disc;
    static Vector3 pixel, restDirection, restOrigin;
    static bool pointing, stick, waiting, held, selecting;

    static OVRCameraRig lastRig;
    static Transform tilt;

    public static void AlignDive(OVRCameraRig rig)
    {
        if (rig != lastRig)
        {
            lastRig = rig;
            tilt = rig.transform.parent;
            if (tilt && tilt.name != "HeadTilt") tilt = null;
        }
        if (!tilt) return;

        // Put the game's animated pitch after heading. Extract the twist around
        // up without a discontinuity when looking straight down. Rotate both
        // eyes about their midpoint so the stereo baseline follows the view.
        Transform middle = rig.centerEyeAnchor;
        Quaternion h = middle.localRotation;
        float length = Mathf.Sqrt(h.y*h.y + h.w*h.w);
        if (length < .0001f) return;
        Quaternion yaw = new Quaternion(0, h.y/length, 0, h.w/length);
        Quaternion pitch = tilt.localRotation;
        Quaternion delta = Quaternion.Inverse(pitch) * yaw * pitch * Quaternion.Inverse(yaw);
        middle.localRotation = delta * h;
        RotateEye(rig.leftEyeAnchor, middle.localPosition, delta);
        RotateEye(rig.rightEyeAnchor, middle.localPosition, delta);
    }

    static void RotateEye(Transform eye, Vector3 midpoint, Quaternion delta)
    {
        eye.localRotation = delta * eye.localRotation;
        eye.localPosition = midpoint + delta * (eye.localPosition - midpoint);
    }

    public static void Apply(ref Vector3 position)
    {
        if (pointing) position = pixel;
    }

    static void Hide()
    {
        if (pointing && cursor) cursor.color = saved;
        if (beam && pointing) beam.gameObject.SetActive(false);
        pointing = selecting = false;
    }

    static void CreateBeam()
    {
        var root = new GameObject("Menu laser");
        root.transform.parent = panel;
        beam = root.AddComponent<LineRenderer>();
        beam.useWorldSpace = true;
        beam.SetVertexCount(2);
        beam.SetWidth(.002f, .003f);
        if (!ink) ink = new Material(Shader.Find("Sprites/Default"));
        ink.renderQueue = 3999;
        beam.sharedMaterial = ink;
        dot = new GameObject("Hit").transform;
        dot.parent = root.transform;
        if (!disc)
        {
            const int sides = 32;
            var verts = new Vector3[sides + 1];
            var triangles = new int[sides * 3];
            for (int i = 0; i < sides; i++)
            {
                float a = i * Mathf.PI * 2 / sides;
                verts[i+1] = new Vector3(Mathf.Cos(a), Mathf.Sin(a), 0);
                triangles[3*i+1] = i+1;
                triangles[3*i+2] = (i+1)%sides + 1;
            }
            disc = new Mesh();
            disc.vertices = verts;
            disc.triangles = triangles;
        }
        dot.gameObject.AddComponent<MeshFilter>().sharedMesh = disc;
        dot.gameObject.AddComponent<MeshRenderer>().sharedMaterial = ink;
    }

    static bool Aim(bool pressed)
    {
        if (!panel || !tracking || !cursor)
        {
            var surface = GameObject.Find("OVRGuiObjectMain");
            var rig = Object.FindObjectOfType(typeof(OVRCameraRig)) as OVRCameraRig;
            var pointer = Object.FindObjectOfType(typeof(Cursor)) as Cursor;
            if (!surface || !rig || !pointer || !rig.leftEyeAnchor) return false;
            panel = surface.transform;
            tracking = rig.leftEyeAnchor.parent;
            cursor = pointer.guiTexture;
        }
        if (!cursor || !cursor.enabled || !panel.gameObject.activeInHierarchy || !panel.renderer.enabled)
            return false;
        Vector3 origin, direction;
        int status = FrameAim(out origin, out direction);
        if (status == 2) { stick = waiting = true; return false; }
        if (status != 1) return false;
        if (waiting)
        {
            restDirection = direction;
            restOrigin = origin;
            waiting = false;
        }
        if (stick && Vector3.Dot(restDirection, direction) > .9945f &&
            (restOrigin - origin).sqrMagnitude < .0064f) return false;
        stick = false;
        origin = tracking.TransformPoint(origin);
        direction = tracking.TransformDirection(direction);
        var ray = new Ray(origin, direction);
        float distance;
        if (!new Plane(panel.up, panel.position).Raycast(ray, out distance) || distance < .04f)
            return false;
        Vector3 hit = ray.GetPoint(distance);
        // Unity's ten-unit Plane has UV (0,0) at local (+5,0,+5).
        Vector3 local = panel.InverseTransformPoint(hit);
        float u = .5f - local.x * .1f, v = .5f - local.z * .1f;
        if (u < 0 || u > 1 || v < 0 || v > 1) return false;
        pixel = new Vector3(u * ScreenEx.width, v * ScreenEx.height, 0);
        if (!beam) CreateBeam();
        if (!pointing)
        {
            saved = cursor.color;
            cursor.color = Color.clear;
            beam.gameObject.SetActive(true);
        }
        ink.color = pressed ? Color.white : new Color(.2f, .95f, 1);
        beam.SetColors(new Color(1,1,1,.25f), new Color(1,1,1,.85f));
        beam.SetPosition(0, origin);
        beam.SetPosition(1, ray.GetPoint(distance - .02f));
        dot.position = hit - direction * .012f;
        dot.rotation = Quaternion.LookRotation(panel.up, panel.forward);
        dot.localScale = Vector3.one * (pressed ? .007f : .011f);
        return true;
    }

    // These values match the contexts in frame_input.h. The pause and
    // results screens both live in the dive scene.
    public static int InputContext()
    {
        if (Utilities.IsMainMenu) return 1;
        var game = GameController.singleton;
        if (game && game.state == GameState.Paused) return 2;
        if (game && game.state == GameState.GameOver) return 3;
        return 0;
    }

    public static int Point(int mask)
    {
        bool down = (mask & 32) != 0;
        bool edge = down && !held;
        held = down;
        if (!Utilities.IsMainMenu)
        {
            if (pointing) Hide();
            return mask;
        }
        if (Aim(down))
        {
            pointing = true;
            selecting = down && (edge || selecting);
            if (selecting) mask |= 1;
        }
        else Hide();
        return mask & ~32;
    }
}
