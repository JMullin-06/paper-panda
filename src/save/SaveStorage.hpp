#pragma once

namespace pp {

// Where save files end up once they are written. On the desktop a written file is already
// permanent, which is what this default does. The browser keeps files in memory, so its
// version copies them into browser storage; a server backend would slot in here too.
class SaveStorage {
public:
  virtual ~SaveStorage() = default;
  // False: what was stored earlier could not be read, so nothing may be written over it.
  virtual bool readable() const { return true; }
  // Save files changed: make them permanent. May finish later.
  virtual void commit() {}
  // True once after a commit has failed.
  virtual bool takeFailure() { return false; }
};

}  // namespace pp
