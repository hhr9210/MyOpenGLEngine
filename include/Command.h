#ifndef COMMAND_H
#define COMMAND_H

#include <memory>
#include <vector>

class ICommand {
public:
    virtual ~ICommand() = default;
    virtual const char* Name() const = 0;
    virtual void Undo() = 0;
    virtual void Redo() = 0;
};

// Linear undo/redo stack. Owns every command; branches are dropped on new push.
class CommandHistory {
public:
    // Perform the command through the history (calls Redo once).
    void Execute(std::unique_ptr<ICommand> cmd);

    // Register an already-applied change (e.g. after an interactive drag).
    void Push(std::unique_ptr<ICommand> cmd);

    bool Undo();
    bool Redo();

    bool CanUndo() const { return !undoStack.empty(); }
    bool CanRedo() const { return !redoStack.empty(); }

    const char* UndoName() const;
    const char* RedoName() const;

    void Clear();

private:
    std::vector<std::unique_ptr<ICommand>> undoStack;
    std::vector<std::unique_ptr<ICommand>> redoStack;
};

#endif
