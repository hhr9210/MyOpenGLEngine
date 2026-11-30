#ifndef SCENE_COMMANDS_H
#define SCENE_COMMANDS_H

#include "Command.h"
#include "Scene.h"

#include <string>

// Interactive TRS edit (gizmo drag or inspector drag). Ids stay stable.
class TransformCommand : public ICommand {
public:
    TransformCommand(Scene& scene, Entity entity,
                     const Transform& before, const Transform& after);

    const char* Name() const override { return "Transform"; }
    void Undo() override;
    void Redo() override;

    bool NoOp() const;

private:
    Scene& scene;
    Entity entity;
    Transform before;
    Transform after;
};

// Structural edits (create / delete / reparent / rename) captured as full
// scene text snapshots. Simple and robust; scenes are small text files.
class SceneSnapshotCommand : public ICommand {
public:
    SceneSnapshotCommand(Scene& scene, std::string before, std::string after,
                         std::string label);

    const char* Name() const override { return label.c_str(); }
    void Undo() override;
    void Redo() override;

    bool NoOp() const { return before == after; }

private:
    Scene& scene;
    std::string before;
    std::string after;
    std::string label;
};

#endif
