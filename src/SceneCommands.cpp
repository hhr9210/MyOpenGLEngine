#include "SceneCommands.h"

TransformCommand::TransformCommand(Scene& scene, Entity entity,
                                   const Transform& before, const Transform& after)
    : scene(scene), entity(entity), before(before), after(after) {
}

bool TransformCommand::NoOp() const {
    return before.position == after.position
        && before.rotation == after.rotation
        && before.scale == after.scale;
}

void TransformCommand::Undo() {
    if (!scene.Valid(entity)) return;
    Transform& t = scene.Xform(entity);
    t.position = before.position;
    t.rotation = before.rotation;
    t.scale = before.scale;
    t.MarkDirty();
}

void TransformCommand::Redo() {
    if (!scene.Valid(entity)) return;
    Transform& t = scene.Xform(entity);
    t.position = after.position;
    t.rotation = after.rotation;
    t.scale = after.scale;
    t.MarkDirty();
}

SceneSnapshotCommand::SceneSnapshotCommand(Scene& scene, std::string before,
                                           std::string after, std::string label)
    : scene(scene), before(std::move(before)), after(std::move(after)),
      label(std::move(label)) {
}

void SceneSnapshotCommand::Undo() {
    scene.Deserialize(before);
}

void SceneSnapshotCommand::Redo() {
    scene.Deserialize(after);
}
