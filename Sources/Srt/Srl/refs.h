/**
 * @file Srl/refs.h
 * Contains definitions of different reference types.
 *
 * @copyright Copyright (C) 2026 Sarmad Khalid Abdullah
 *
 * @license This file is released under Alusus Public License, Version 1.0.
 * For details on usage and copying conditions read the full license in the
 * accompanying license file or at <https://alusus.org/license.html>.
 */
//==============================================================================

#ifndef SRL_REFS_H
#define SRL_REFS_H

namespace Srl
{

template<class T> class WRef;

//==============================================================================
// RefCounter
// A ref counting object to be used by the shared references.
class RefCounter
{
  //=================
  // Member Variables

  public: Int count;
  public: Bool singleAllocation;
  public: void (*terminator)(void*);
  public: void *managedObj;

  //=================
  // Member Functions

  public: static RefCounter* alloc(ArchInt size, void (*terminator)(void*)) {
    #if __APPLE__
    static ArchInt alignedSize = 16 * ((sizeof(RefCounter) + 15) / 16);
    #else
    static ArchInt alignedSize = 8 * ((sizeof(RefCounter) + 7) / 8);
    #endif
    RefCounter *refCounter;
    refCounter = (RefCounter*)malloc(alignedSize + size);
    refCounter->count = 0;
    refCounter->singleAllocation = true;
    refCounter->terminator = terminator;
    refCounter->managedObj = (void*)((ArchInt)refCounter + alignedSize);
    return refCounter;
  }

  public: static RefCounter* alloc(void *managedObj, void (*terminator)(void*)) {
    RefCounter *refCounter;
    refCounter = (RefCounter*)malloc(sizeof(RefCounter));
    refCounter->count = 0;
    refCounter->singleAllocation = false;
    refCounter->terminator = terminator;
    refCounter->managedObj = managedObj;
    return refCounter;
  }

  public: static void release(RefCounter *refCounter) {
    refCounter->terminator(refCounter->managedObj);
    if (!refCounter->singleAllocation) {
      free(refCounter->managedObj);
    }
    free(refCounter);
  }
}; // class


//==============================================================================
// SRef
// Shared Reference
template<class T> class SRef
{
  friend WRef<T>;

  //=================
  // Member Variables

  protected: RefCounter *refCounter;
  protected: T *obj;

  //==========================
  // Constructors & Destructor

  public: SRef() {
    this->_init();
  }

  public: SRef(SRef<T> const &r) {
    this->_init();
    this->assign(r);
  }

  public: SRef(SRef<T> &&r) {
    this->_init();
    this->assign(r);
  }

  public: template<class T2> SRef(SRef<T2> const &p) {
    this->_init();
    this->assign(p.getRefCounter(), p.get());
  }

  public: template<class T2> SRef(SRef<T2> &&p) {
    this->_init();
    this->assign(p.getRefCounter(), p.get());
  }

  public: SRef(WRef<T> const &r) {
    this->_init();
    this->assign(r);
  };

  public: SRef(WRef<T> &&r) {
    this->_init();
    this->assign(r);
  };

  public: template<class T2> SRef(WRef<T2> const &p) {
    this->_init();
    this->assign(p.getRefCounter(), p.get());
  }

  public: template<class T2> SRef(WRef<T2> &&p) {
    this->_init();
    this->assign(p.getRefCounter(), p.get());
  }

  public: SRef(RefCounter *c, T *r) {
    this->_init();
    this->assign(c, r);
  };

  public: SRef(T *r) {
    this->_init();
    this->own(r);
  }

  public: ~SRef() {
    this->release();
  }

  //=================
  // Member Functions

  protected: void _init() {
    this->refCounter = 0;
    this->obj = 0;
  }

  public: T* alloc() {
    this->release();
    this->refCounter = RefCounter::alloc(sizeof(T), &SRef<T>::terminate);
    this->refCounter->count = 1;
    this->obj = (T*)this->refCounter->managedObj;
    return this->obj;
  }

  public: static SRef<T> allocToNew() {
    SRef<T> r;
    r.alloc();
    return r;
  }

  public: template<class ...ARGS> void construct(ARGS... args) {
    this->alloc();
    new(this->refCounter->managedObj) T(args...);
  }

  public: template<class ...ARGS> static SRef<T> constructToNew(ARGS... args) {
    SRef<T> r;
    r.construct(args...);
    return r;
  }

  public: void own(T *existingObj) {
    if (existingObj == this->obj) return;
    this->release();
    if (existingObj != 0) {
      this->refCounter = RefCounter::alloc(existingObj, &SRef<T>::terminate);
      this->refCounter->count = 1;
      this->obj = existingObj;
    }
  }

  public: static SRef<T> ownToNew(T *existingObj) {
    SRef<T> r;
    r.own(existingObj);
    return r;
  }

  public: void release() {
    if (this->refCounter != 0) {
      --this->refCounter->count;
      if (this->refCounter->count == 0) {
        RefCounter::release(this->refCounter);
      }
      this->_init();
    }
  }

  public: void assign(SRef<T> const &sr) {
    this->assign(sr.refCounter, sr.obj);
  }

  public: void assign(WRef<T> const &wr) {
    this->assign(wr.refCounter, wr.obj);
  }

  public: void assign(RefCounter *c, T *r) {
    if (c != this->refCounter) {
      this->release();
      this->refCounter = c;
      if (this->refCounter != 0) {
        ++this->refCounter->count;
      }
    }
    this->obj = r;
  }

  public: T* get() const {
    return this->obj;
  }

  public: RefCounter* getRefCounter() const {
    return this->refCounter;
  }

  private: static void terminate(void *p) {
    ((T*)p)->~T();
  }

  //==========
  // Operators

  public: T* operator->() const {
    return this->obj;
  }

  public: SRef<T>& operator=(SRef<T> const &r) {
    this->assign(r.getRefCounter(), r.get());
    return *this;
  }

  public: SRef<T>& operator=(SRef<T> &&r) {
    this->assign(r.getRefCounter(), r.get());
    return *this;
  }

  public: template<class T2> SRef<T>& operator=(SRef<T2> const &r) {
    this->assign(r.getRefCounter(), r.get());
    return *this;
  }

  public: template<class T2> SRef<T>& operator=(SRef<T2> &&r) {
    this->assign(r.getRefCounter(), r.get());
    return *this;
  }

  public: SRef<T>& operator=(WRef<T> const &r) {
    this->assign(r.getRefCounter(), r.get());
    return *this;
  }

  public: SRef<T>& operator=(WRef<T> &&r) {
    this->assign(r.getRefCounter(), r.get());
    return *this;
  }

  public: template<class T2> SRef<T>& operator=(WRef<T2> const &r) {
    this->assign(r.getRefCounter(), r.get());
    return *this;
  }

  public: template<class T2> SRef<T>& operator=(WRef<T2> &&r) {
    this->assign(r.getRefCounter(), r.get());
    return *this;
  }

  public: Bool operator==(T *obj) const {
    return this->obj == obj;
  }

  public: Bool operator==(std::nullptr_t p) const {
    return this->obj == p;
  }
}; // class


//==============================================================================
// WRef
// Weak Reference
template<class T> class WRef
{
  friend SRef<T>;

  //=================
  // Member Variables

  protected: RefCounter *refCounter;
  protected: T *obj;

  //==========================
  // Constructors & Destructor

  public: WRef() {
    this->_init();
  }

  public: WRef(SRef<T> const &r) {
    this->_init();
    this->assign(r);
  }

  public: WRef(SRef<T> &&r) {
    this->_init();
    this->assign(r);
  }

  public: template<class T2> WRef(SRef<T2> const &p) {
    this->_init();
    this->assign(p.getRefCounter(), p.get());
  }

  public: template<class T2> WRef(SRef<T2> &&p) {
    this->_init();
    this->assign(p.getRefCounter(), p.get());
  }

  public: WRef(WRef<T> const &r) {
    this->_init();
    this->assign(r);
  };

  public: WRef(WRef<T> &&r) {
    this->_init();
    this->assign(r);
  };

  public: template<class T2> WRef(WRef<T2> const &p) {
    this->_init();
    this->assign(p.getRefCounter(), p.get());
  }

  public: template<class T2> WRef(WRef<T2> &&p) {
    this->_init();
    this->assign(p.getRefCounter(), p.get());
  }

  public: WRef(RefCounter *c, T *r) {
    this->_init();
    this->assign(c, r);
  };

  //=================
  // Member Functions

  protected: void _init() {
    this->refCounter = 0;
    this->obj = 0;
  }

  public: void release() {
    this->_init();
  }

  public: void assign(SRef<T> const &r) {
    this->refCounter = r.refCounter;
    this->obj = r.obj;
  }

  public: void assign(WRef<T> const &r) {
    this->refCounter = r.refCounter;
    this->obj = r.obj;
  }

  public: void assign(RefCounter *c, T *r) {
    this->refCounter = c;
    this->obj = r;
  };

  public: T* get() const {
    return this->obj;
  }

  public: RefCounter* getRefCounter() const {
    return this->refCounter;
  }

  //==========
  // Operators

  public: T* operator->() const {
    return this->obj;
  }

  public: WRef<T>& operator=(SRef<T> const &r) {
    this->assign(r.getRefCounter(), r.get());
    return *this;
  }

  public: WRef<T>& operator=(SRef<T> &&r) {
    this->assign(r.getRefCounter(), r.get());
    return *this;
  }

  public: template<class T2> WRef<T>& operator=(SRef<T2> const &r) {
    this->assign(r.getRefCounter(), r.get());
    return *this;
  }

  public: template<class T2> WRef<T>& operator=(SRef<T2> &&r) {
    this->assign(r.getRefCounter(), r.get());
    return *this;
  }

  public: WRef<T>& operator=(WRef<T> const &r) {
    this->assign(r.getRefCounter(), r.get());
    return *this;
  }

  public: WRef<T>& operator=(WRef<T> &&r) {
    this->assign(r.getRefCounter(), r.get());
    return *this;
  }

  public: template<class T2> WRef<T>& operator=(WRef<T2> const &r) {
    this->assign(r.getRefCounter(), r.get());
    return *this;
  }

  public: template<class T2> WRef<T>& operator=(WRef<T2> &&r) {
    this->assign(r.getRefCounter(), r.get());
    return *this;
  }

  public: Bool operator==(T *obj) const {
    return this->obj == obj;
  }

  public: Bool operator==(std::nullptr_t p) const {
    return this->obj == p;
  }
}; // class


//==============================================================================
// Global Operators

template<typename T>
inline Bool operator==(SRef<T> const & r, std::nullptr_t) {
  return r.get() == nullptr;
}

template<typename T>
inline Bool operator!=(SRef<T> const & r, std::nullptr_t) {
  return r.get() != nullptr;
}

template<typename T>
inline Bool operator==(WRef<T> const & r, std::nullptr_t) {
  return r.get() == nullptr;
}

template<typename T>
inline Bool operator!=(WRef<T> const & r, std::nullptr_t) {
  return r.get() != nullptr;
}

} // namespace

#endif
