#include <litho_Anim/Animator.h>
#include <litho_Preview/Preview.h>

#include <memory>

// Pip as plain shapes, one or two per joint, sized from the rig's Dimensions, on a
// scripted walk over bumpy ground:
//   0 idle, 2 walk, 5 run, 6.5 turn, 8.2 jump, 9.6 stop, 11 strike at the post,
//   12.5 celebrate, 14.5 startle, 17 listen, 19 awed
using namespace Litho;
using namespace Litho::Anim;
using EACPModels::Material;
using EACPModels::Mesh;
using EACPModels::Model;
using EACPModels::Node;
using EACPModels::Primitive;

namespace
{
constexpr auto rate = 120.f;

float heightAt(float x, float z)
{
    return 0.07f * std::sin(x * 1.1f + 0.4f) * std::cos(z * 0.9f)
           + 0.02f * std::sin(x * 3.1f) * std::sin(z * 2.7f + 1.f);
}

GroundPoint groundAt(float x, float z)
{
    constexpr auto e = 0.01f;
    auto across = (heightAt(x + e, z) - heightAt(x - e, z)) / (2.f * e);
    auto along = (heightAt(x, z + e) - heightAt(x, z - e)) / (2.f * e);
    return {heightAt(x, z), normalize(Vec3 {-across, 1.f, -along})};
}

int addMaterial(Model& model, const Vec4& colour, float glow = 0.f)
{
    auto material = Material {};
    material.baseColourFactor = colour;
    material.metallicFactor = 0.f;
    material.roughnessFactor = 0.6f;
    material.emissiveFactor = colour.xyz();
    material.emissiveStrength = glow;
    model.materials.add(material);
    return model.materials.size() - 1;
}

int addNode(Model& model, const Primitive& primitive)
{
    auto mesh = Mesh {};
    mesh.bounds = primitive.bounds;
    mesh.primitives.add(primitive);
    model.meshes.add(mesh);

    auto node = Node {};
    node.meshIndex = model.meshes.size() - 1;
    model.nodes.add(node);
    return model.nodes.size() - 1;
}

Primitive unitBox(int material)
{
    auto box = Primitive {.materialIndex = material};
    auto face = [&](Vec3 origin, Vec3 across, Vec3 upward)
    { EACPModels::appendParallelogram(box, origin * 0.5f, across, upward); };
    face({-1, -1, 1}, {1, 0, 0}, {0, 1, 0});
    face({1, -1, -1}, {-1, 0, 0}, {0, 1, 0});
    face({1, -1, 1}, {0, 0, -1}, {0, 1, 0});
    face({-1, -1, -1}, {0, 0, 1}, {0, 1, 0});
    face({-1, 1, 1}, {1, 0, 0}, {0, 0, -1});
    face({-1, -1, -1}, {1, 0, 0}, {0, 0, 1});
    return box;
}

Primitive bumpyGround(int material)
{
    auto ground = Primitive {.materialIndex = material};
    constexpr auto cells = 220;
    constexpr auto size = 0.15f;
    auto at = [](int x, int z)
    {
        auto px = (float) (x - cells / 2) * size;
        auto pz = (float) (z - cells / 3) * size;
        return Vec3 {px, heightAt(px, pz), pz};
    };

    for (auto z = 0; z < cells; ++z)
    {
        for (auto x = 0; x < cells; ++x)
        {
            auto shade = (x / 4 + z / 4) % 2 == 0 ? 1.f : 0.78f;
            auto corners = eacp::Array<Vec3, 4> {
                at(x, z + 1), at(x + 1, z + 1), at(x + 1, z), at(x, z)};
            auto normal = normalize(
                cross(corners[1] - corners[0], corners[3] - corners[0]));
            EACPModels::appendQuad(
                ground, corners, normal, {shade, shade, shade, 1.f});
        }
    }

    return ground;
}

struct Part
{
    Joint joint;
    int node;
    Vec3 centre;
    Vec3 size;
};

struct Figure
{
    void add(Model& model, Joint joint, bool round, int material, Vec3 centre, Vec3 size)
    {
        auto shape = round ? EACPModels::makeUvSphere(
                                 {.radius = 0.5f, .materialIndex = material})
                           : unitBox(material);
        parts.push_back({joint, addNode(model, shape), centre, size});
    }

    void build(Model& model)
    {
        auto& d = dimensions;
        auto shell = addMaterial(model, {0.75f, 0.62f, 0.42f, 1.f});
        auto left = addMaterial(model, {0.20f, 0.42f, 0.65f, 1.f});
        auto right = addMaterial(model, {0.62f, 0.20f, 0.14f, 1.f});
        auto dark = addMaterial(model, {0.05f, 0.05f, 0.06f, 1.f});
        auto glow = addMaterial(model, {1.f, 0.75f, 0.35f, 1.f}, 6.f);
        auto cloth = addMaterial(model, {0.70f, 0.09f, 0.07f, 1.f});
        auto wood = addMaterial(model, {0.35f, 0.20f, 0.10f, 1.f});

        auto bone = [&](Joint joint, float size, float radius, int material)
        {
            add(model,
                joint,
                false,
                material,
                {0.f, -size * 0.5f, 0.f},
                {radius * 1.8f, size, radius * 1.8f});
            add(model, joint, true, material, {}, Vec3 {1.f, 1.f, 1.f} * radius * 2.6f);
        };

        auto ball = [](float radius) { return Vec3 {1.f, 1.f, 1.f} * radius * 2.f; };

        add(model, Joint::Pelvis, true, dark, {}, ball(d.pelvisRadius));
        add(model, Joint::Body, true, shell, d.bodyCentre, d.bodySize);
        add(model,
            Joint::Lantern,
            true,
            glow,
            {},
            {d.lanternRadius * 2.f, d.lanternRadius * 2.f, d.lanternDepth});
        add(model, Joint::Head, true, shell, d.headCentre, ball(d.headRadius));
        add(model,
            Joint::Head,
            true,
            dark,
            d.headCentre + Vec3 {0.f, 0.005f, 0.035f},
            {0.27f, 0.17f, 0.26f});

        for (auto side: {Side::Left, Side::Right})
        {
            auto colour = side == Side::Left ? left : right;
            add(model,
                eyeJoint(side),
                false,
                glow,
                {},
                {d.eyeWidth, d.eyeHeight, d.eyeThickness});

            auto arm = armJoint(side);
            bone(arm, d.armUpper, d.armRadius, colour);
            bone(offsetJoint(arm, 1), d.armLower, d.armRadius, colour);
            add(model,
                offsetJoint(arm, 2),
                true,
                dark,
                d.gripOffset,
                ball(d.handRadius));

            auto leg = legJoint(side);
            bone(leg, d.legUpper, d.legRadius, colour);
            bone(offsetJoint(leg, 1), d.legLower, d.legRadius, colour);
            add(model,
                offsetJoint(leg, 2),
                false,
                dark,
                {0.f, -d.ankleHeight * 0.5f, (d.footToe - d.footHeel) * 0.5f},
                {d.footWidth, d.ankleHeight, d.footLength()});
        }

        for (auto index = 0; index < antennaCount; ++index)
            add(model,
                antennaJoint(index),
                false,
                dark,
                {0.f, d.antennaSegment * 0.5f, 0.f},
                {d.antennaRadius * 2.f, d.antennaSegment, d.antennaRadius * 2.f});

        add(model,
            Joint::Antenna2,
            true,
            glow,
            {0.f, d.antennaSegment, 0.f},
            ball(d.antennaBulbRadius));

        for (auto index = 0; index < scarfCount; ++index)
            add(model,
                scarfJoint(index),
                false,
                cloth,
                {0.f, -d.scarfSegment * 0.5f, 0.f},
                {d.scarfWidth, d.scarfSegment, 0.012f});

        add(model,
            Joint::Mallet,
            false,
            wood,
            {0.f, d.malletHandle * 0.5f - d.malletButt, 0.f},
            {d.malletHandleRadius * 2.f, d.malletHandle, d.malletHandleRadius * 2.f});
        add(model,
            Joint::Mallet,
            false,
            shell,
            {0.f, d.malletHeadOffset, 0.f},
            {d.malletHeadRadius * 1.8f, d.malletHeadRadius * 1.8f, d.malletHeadLength});
    }

    std::vector<Part> parts;
};

struct Show
{
    void step()
    {
        auto dt = 1.f / rate;
        auto time = (float) steps / rate;
        ++steps;
        auto at = [&](float moment)
        { return time <= moment && moment < time + dt * 0.999f; };

        auto speed = time < 2.f ? 0.f : time < 5.f ? 1.4f : time < 9.6f ? 4.8f : 0.f;
        auto heading = time < 6.5f ? halfPi : halfPi - (time - 6.5f) * 1.9f;
        heading = std::max(heading, -halfPi);
        auto change =
            clampedLength(forwardOf(heading) * speed - flat(input.velocity), 24.f * dt);
        input.velocity += change;

        if (at(8.2f))
        {
            input.velocity.y = 4.2f;
            input.grounded = false;
        }

        if (!input.grounded)
            input.velocity.y -= 9.8f * dt;

        input.position += input.velocity * dt;
        auto ground = heightAt(input.position.x, input.position.z);

        if (input.grounded || input.position.y <= ground)
        {
            input.position.y = ground;
            input.velocity.y = 0.f;
            input.grounded = true;
        }

        if (at(10.6f))
        {
            post = input.position + forwardOf(pip.facingYaw()) * 0.95f;
            post.y = heightAt(post.x, post.z);
        }

        if (at(11.f))
            pip.startStrike(post + up * 0.72f
                            - forwardOf(pip.facingYaw()) * 0.10f);
        if (at(12.5f))
            pip.celebrate();
        if (at(14.5f))
            pip.startle();
        if (at(17.f))
            pip.setListening(input.position + Vec3 {4.f, 1.5f, 4.f});
        if (at(19.f))
        {
            pip.setListening({});
            pip.setMood(Mood::Awed);
        }

        pip.update(input, dt);
    }

    Animator pip {{.ground = groundAt, .seed = 4}};
    AnimatorInput input {.position = {-6.f, heightAt(-6.f, 0.f), 0.f}};
    Vec3 post {0.f, -5.f, 0.f};
    int steps = 0;
};
} // namespace

int main(int argc, char** argv)
{
    auto scene = Preview::Scene {.title = "Pip"};
    auto& model = scene.model;
    auto grass = addMaterial(model, {0.36f, 0.42f, 0.30f, 1.f});
    auto stone = addMaterial(model, {0.45f, 0.45f, 0.50f, 1.f});
    addNode(model, bumpyGround(grass));
    auto post = addNode(model, unitBox(stone));

    auto figure = std::make_shared<Figure>();
    figure->build(model);
    auto show = std::make_shared<Show>();

    // The camera follows from where it starts. --cam holds it still instead.
    auto offset = std::make_shared<std::optional<Vec3>>();

    scene.camera = {.eye = {1.2f, 1.0f, 2.2f}, .target = {0.f, 0.48f, 0.f}};
    scene.onFrame = [=](Preview::Frame& frame)
    {
        while ((float) show->steps / rate < frame.time)
            show->step();

        auto pose = EACPModels::restPose(frame.model);

        for (auto& part: figure->parts)
        {
            auto matrix = show->pip.worldMatrix(part.joint) * Mat4::translation(part.centre)
                          * Mat4::scale(part.size);
            pose.locals[part.node] = matrix.decompose();
        }

        pose.locals[post] = {.translation = show->post + up * 0.4f,
                             .scale = {0.2f, 1.1f, 0.2f}};
        frame.pose.update(frame.model, pose);

        if (!*offset)
            *offset = frame.camera.eye;

        auto centre = show->input.position;
        frame.camera.eye = centre + **offset;
        frame.camera.target = centre + up * 0.48f;
    };

    return Preview::run(argc, argv, std::move(scene));
}
