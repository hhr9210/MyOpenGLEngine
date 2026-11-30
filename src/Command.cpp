#include "Command.h"

void CommandHistory::Execute(std::unique_ptr<ICommand> cmd) {
    if (!cmd) return;
    cmd->Redo();
    Push(std::move(cmd));
}

void CommandHistory::Push(std::unique_ptr<ICommand> cmd) {
    if (!cmd) return;
    undoStack.push_back(std::move(cmd));
    redoStack.clear(); // new branch invalidates the redo chain
}

bool CommandHistory::Undo() {
    if (undoStack.empty()) return false;
    std::unique_ptr<ICommand> cmd = std::move(undoStack.back());
    undoStack.pop_back();
    cmd->Undo();
    redoStack.push_back(std::move(cmd));
    return true;
}

bool CommandHistory::Redo() {
    if (redoStack.empty()) return false;
    std::unique_ptr<ICommand> cmd = std::move(redoStack.back());
    redoStack.pop_back();
    cmd->Redo();
    undoStack.push_back(std::move(cmd));
    return true;
}

const char* CommandHistory::UndoName() const {
    return undoStack.empty() ? "" : undoStack.back()->Name();
}

const char* CommandHistory::RedoName() const {
    return redoStack.empty() ? "" : redoStack.back()->Name();
}

void CommandHistory::Clear() {
    undoStack.clear();
    redoStack.clear();
}
