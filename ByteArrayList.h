#ifndef BYTE_ARRAY_LIST_H
#define BYTE_ARRAY_LIST_H

#include <Arduino.h>

struct ByteArray {
  byte* data;
  size_t length;
};

class ByteArrayList {
  private:
    ByteArray* _items;
    size_t _index;
    size_t _count;
    size_t _capacity;

  public:
    ByteArrayList(size_t capacity = 10);
    ~ByteArrayList();

    bool add(byte* data, size_t length);
    ByteArray get_item(int index);
    size_t count();
};

#endif


ByteArrayList::ByteArrayList(size_t capacity) {
  _index = -1;
  _count = 0;
  _capacity = capacity;
  _items = (ByteArray*) malloc(_capacity * sizeof(ByteArray));
}

ByteArrayList::~ByteArrayList() {
  for (size_t i = 0; i < _capacity; i++) {
    free(_items[i].data);
  }
  free(_items);
}

size_t ByteArrayList::count() {
  return _count;
}

bool ByteArrayList::add(byte* data, size_t length) {

  if (++_index == _capacity) {
    _index = 0;
  }

  if (_count < _capacity) {
    _count += 1;
  }

  _items[_index].data = (byte*) malloc(length);
  if (_items[_index].data == NULL) return false;

  memcpy(_items[_index].data, data, length);
  _items[_index].length = length;

  return true;
}

ByteArray ByteArrayList::get_item(int index) {

  if (index >= _count) {
  }

  int real_index = (int)_index - index;
  
  if (real_index < 0) {
    real_index = _capacity + real_index;
  }
  
  return _items[real_index];
}
