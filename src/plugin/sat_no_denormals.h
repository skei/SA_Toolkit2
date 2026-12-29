#ifndef sat_no_denormals_included
#define sat_no_denormals_included
//----------------------------------------------------------------------

/*
  flush-to-zero for as long as the object lives. put one at the top of
  anything that processes audio. the previous cpu state is restored, so
  the host doesn't notice.
*/

#ifdef __SSE2__
  #include <xmmintrin.h>
#endif

class SAT_NoDenormals {

#ifdef __SSE2__

private:
  unsigned int MState = 0;
public:
  SAT_NoDenormals() {
    MState = _mm_getcsr();
    _mm_setcsr(MState | 0x8040); // flush-to-zero + denormals-are-zero
  }
  ~SAT_NoDenormals() {
    _mm_setcsr(MState);
  }

#else

public:
  SAT_NoDenormals() {} // todo: arm

#endif

};

//----------------------------------------------------------------------
#endif
