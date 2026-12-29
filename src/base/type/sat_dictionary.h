#ifndef sat_dictionary_included
#define sat_dictionary_included
//----------------------------------------------------------------------

/*
  a short list of values, each with a name

  * looks through all the names, one by one, so it's for tens of items, not thousands
  * only the pointer to the name is kept, so the text must live as long as the dictionary
*/

//----------------------------------------------------------------------

#include "base/type/sat_array.h"

//----------------------------------------------------------------------

template <class T>
class SAT_Dictionary {

//------------------------------
private:
//------------------------------

  struct Entry {
    const char* key;
    T           data;
  };

  SAT_Array<Entry> MEntries = {};

//------------------------------
public:
//------------------------------

  uint32_t size() {
    return MEntries.size();
  }

  //----------

  // returns -1 if it isn't there

  int32_t findItem(const char* AName) {
    int32_t index = (int32_t)MEntries.size() - 1;
    while ((index >= 0) && (strcmp(MEntries[index].key,AName) != 0)) index -= 1;
    return index;
  }

  //----------

  bool hasItem(const char* AName) {
    return (findItem(AName) >= 0);
  }

  //----------

  // returns an empty value (0, nullptr) if it isn't there

  T getItem(const char* AName) {
    int32_t index = findItem(AName);
    return (index >= 0) ? MEntries[index].data : T();
  }

  //----------

  // returns false, and changes nothing, if the name is taken

  bool addItem(const char* AName, T AValue) {
    if (hasItem(AName)) return false;
    Entry entry = { AName, AValue };
    MEntries.append(entry);
    return true;
  }

  //----------

  // returns false if it isn't there

  bool removeItem(const char* AName) {
    int32_t index = findItem(AName);
    if (index < 0) return false;
    MEntries.remove((uint32_t)index);
    return true;
  }

};

//----------------------------------------------------------------------
#endif
