#include "gtest/gtest.h"

#include "base/abc/abc.h"
#include "misc/util/abc_namespaces.h"

// abcBalance.c has no internal header and its core helpers are file-local
// (declared static at abcBalance.c:30-35). The only way to unit-test them is
// to compile the file into this test binary.
// - Namespace build: include it unwrapped. The file opens namespace
//   ABC_NAMESPACE itself; wrapping it would nest the functions one level
//   deeper, into ABC_NAMESPACE::ABC_NAMESPACE, where the tests cannot see them.
// - Default build: wrap it in extern "C", so its symbols match libabc.
#if defined(ABC_NAMESPACE)
#include "base/abci/abcBalance.c"
#elif defined(__cplusplus)
extern "C" {
#include "base/abci/abcBalance.c"
}
#else
#include "base/abci/abcBalance.c"
#endif

ABC_NAMESPACE_IMPL_START

// Abc_NodeBalanceCone_rec appends to vSuper and marks every object it
// collects (fMarkB on the regular node). The wrapper Abc_NodeBalanceCone
// starts every collection with an empty list (abcBalance.c:317) and unmarks
// when the collection is over (abcBalance.c:322-323). Tests that call the
// _rec function directly do both here, so that the network can be walked
// again and deleted (Abc_NtkDelete warns about objects that still carry a
// mark).
static void BalTest_UnmarkAndClear( Vec_Ptr_t * vSuper )
{
    for ( int i = 0; i < Vec_PtrSize( vSuper ); i++ )
        Abc_ObjRegular( (Abc_Obj_t *)Vec_PtrEntry( vSuper, i ) )->fMarkB = 0;
    Vec_PtrClear( vSuper );
}

/*!
  \brief Step 1 of balancing: collect the inputs of a chained AND gate
  (Abc_NodeBalanceCone_rec).

  An AIG can only hold 2-input gates, so the 4-input AND a*b*c*d is stored as
  a chain. Abc_NodeBalanceCone_rec walks down from the root and keeps going
  through every fanin that is itself an AND node, pushing the inputs it
  cannot pass (here: the primary inputs) into vSuper.

  The order is child0-first. Abc_AigAndCreate stores the fanin with the
  smaller object Id as child0 (abcAig.c:327), so n2 = n1 & c is stored as
  AND(c, n1) and n3 = n2 & d as AND(d, n2). The walk therefore collects
  d, c, a, b rather than a, b, c, d.
*/
TEST(BalTest, ConeRecCollectsAndChainInputs) {
    Abc_Ntk_t * pNtk = Abc_NtkAlloc( ABC_NTK_STRASH, ABC_FUNC_AIG, 1 );
    Abc_Aig_t * pMan = (Abc_Aig_t *)pNtk->pManFunc;
    Abc_Obj_t * a  = Abc_NtkCreatePi( pNtk );   // Id 1
    Abc_Obj_t * b  = Abc_NtkCreatePi( pNtk );   // Id 2
    Abc_Obj_t * c  = Abc_NtkCreatePi( pNtk );   // Id 3
    Abc_Obj_t * d  = Abc_NtkCreatePi( pNtk );   // Id 4
    Abc_Obj_t * n1 = Abc_AigAnd( pMan, a, b );   // Id 5, level 1
    Abc_Obj_t * n2 = Abc_AigAnd( pMan, n1, c );  // Id 6, level 2
    Abc_Obj_t * n3 = Abc_AigAnd( pMan, n2, d );  // Id 7, level 3

    Vec_Ptr_t * vSuper = Vec_PtrAlloc( 8 );
    // fFirst = 1: the root itself is never treated as a leaf
    int RetValue = Abc_NodeBalanceCone_rec( n3, vSuper, 1, 0, 0 );

    // no literal appears twice
    EXPECT_EQ( RetValue, 0 );
    // n1 and n2 have a single fanout each, so the walk crosses both
    EXPECT_EQ( Vec_PtrSize( vSuper ), 4 );
    // child0-first depth-first order
    EXPECT_EQ( (const void *)Vec_PtrEntry( vSuper, 0 ), (const void *)d );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vSuper, 1 ), (const void *)c );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vSuper, 2 ), (const void *)a );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vSuper, 3 ), (const void *)b );
    // the collected inputs are left marked (see BalTest_UnmarkAndClear)
    EXPECT_EQ( (int)a->fMarkB, 1 );
    EXPECT_EQ( (int)b->fMarkB, 1 );
    EXPECT_EQ( (int)c->fMarkB, 1 );
    EXPECT_EQ( (int)d->fMarkB, 1 );
    BalTest_UnmarkAndClear( vSuper );

    Vec_PtrFree( vSuper );
    Abc_NtkDelete( pNtk );
}

/*!
  \brief Step 2 of balancing: a complemented edge ends the walk
  (Abc_NodeBalanceCone_rec).

  The walk crosses a fanin only when the edge into it is positive, because
  x & (y & z) is the 3-input AND x & y & z while x & !(y & z) is not. So a
  complemented edge is a leaf whether it points at a primary input or at an
  AND gate, and neither -d nor -s changes that (abcBalance.c:363 tests the
  complement before it looks at the flags).

  The literal is pushed as it is, complement bit included, and the mark goes
  onto the regular node behind it.
*/
TEST(BalTest, ConeRecStopsAtComplementedEdge) {
    Abc_Ntk_t * pNtk = Abc_NtkAlloc( ABC_NTK_STRASH, ABC_FUNC_AIG, 1 );
    Abc_Aig_t * pMan = (Abc_Aig_t *)pNtk->pManFunc;
    Abc_Obj_t * a  = Abc_NtkCreatePi( pNtk );   // Id 1
    Abc_Obj_t * b  = Abc_NtkCreatePi( pNtk );   // Id 2
    Abc_Obj_t * c  = Abc_NtkCreatePi( pNtk );   // Id 3
    Abc_Obj_t * d  = Abc_NtkCreatePi( pNtk );   // Id 4
    Abc_Obj_t * m1 = Abc_AigAnd( pMan, b, c );               // Id 5, level 1
    Abc_Obj_t * n1 = Abc_AigAnd( pMan, Abc_ObjNot(a), m1 );  // Id 6, level 2:  !a & (b & c)
    Abc_Obj_t * m2 = Abc_AigAnd( pMan, b, d );               // Id 7, level 1
    Abc_Obj_t * n2 = Abc_AigAnd( pMan, a, Abc_ObjNot(m2) );  // Id 8, level 2:  a & !(b & d)
    // both inner ANDs have a single fanout, so only the edge polarity can stop the walk
    ASSERT_EQ( Abc_ObjFanoutNum(m1), 1 );
    ASSERT_EQ( Abc_ObjFanoutNum(m2), 1 );

    Vec_Ptr_t * vSuper = Vec_PtrAlloc( 8 );

    // complemented edge to a primary input: m1 is crossed, !a is kept as is
    int RetValue = Abc_NodeBalanceCone_rec( n1, vSuper, 1, 0, 0 );
    EXPECT_EQ( RetValue, 0 );
    EXPECT_EQ( Vec_PtrSize( vSuper ), 3 );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vSuper, 0 ), (const void *)Abc_ObjNot(a) );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vSuper, 1 ), (const void *)b );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vSuper, 2 ), (const void *)c );
    // the mark sits on the regular node, behind the complement bit
    EXPECT_EQ( (int)a->fMarkB, 1 );
    EXPECT_EQ( (int)m1->fMarkB, 0 );
    BalTest_UnmarkAndClear( vSuper );

    // complemented edge to an AND gate: the gate is not crossed
    RetValue = Abc_NodeBalanceCone_rec( n2, vSuper, 1, 0, 0 );
    EXPECT_EQ( RetValue, 0 );
    EXPECT_EQ( Vec_PtrSize( vSuper ), 2 );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vSuper, 0 ), (const void *)a );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vSuper, 1 ), (const void *)Abc_ObjNot(m2) );
    EXPECT_EQ( (int)m2->fMarkB, 1 );
    EXPECT_EQ( (int)b->fMarkB, 0 );
    BalTest_UnmarkAndClear( vSuper );

    // the two duplication flags do not open a complemented edge
    RetValue = Abc_NodeBalanceCone_rec( n2, vSuper, 1, 1, 1 );
    EXPECT_EQ( RetValue, 0 );
    EXPECT_EQ( Vec_PtrSize( vSuper ), 2 );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vSuper, 1 ), (const void *)Abc_ObjNot(m2) );
    BalTest_UnmarkAndClear( vSuper );

    Vec_PtrFree( vSuper );
    Abc_NtkDelete( pNtk );
}

/*!
  \brief Step 2 of balancing, continued: an AND gate shared with other gates
  is a leaf (Abc_NodeBalanceCone_rec).

  Crossing a gate means building its logic again inside the gate being
  balanced. To avoid that, the walk stops at an AND with more than one fanout
  (abcBalance.c:363). Options -d (fDuplicate) and -s (fSelective) remove this
  stop; for the walk they act identically.

  m = a & b feeds both n1 and n2, so for n1 the walk collects m itself rather
  than a and b. With a duplication flag set, it collects a and b.
*/
TEST(BalTest, ConeRecStopsAtSharedAnd) {
    Abc_Ntk_t * pNtk = Abc_NtkAlloc( ABC_NTK_STRASH, ABC_FUNC_AIG, 1 );
    Abc_Aig_t * pMan = (Abc_Aig_t *)pNtk->pManFunc;
    Abc_Obj_t * a  = Abc_NtkCreatePi( pNtk );   // Id 1
    Abc_Obj_t * b  = Abc_NtkCreatePi( pNtk );   // Id 2
    Abc_Obj_t * c  = Abc_NtkCreatePi( pNtk );   // Id 3
    Abc_Obj_t * d  = Abc_NtkCreatePi( pNtk );   // Id 4
    Abc_Obj_t * m  = Abc_AigAnd( pMan, a, b );   // Id 5, level 1
    Abc_Obj_t * n1 = Abc_AigAnd( pMan, m, c );   // Id 6, level 2, stored as AND(c, m)
    Abc_Obj_t * n2 = Abc_AigAnd( pMan, m, d );   // Id 7, level 2
    // m is shared: its two fanouts are n1 and n2
    ASSERT_EQ( Abc_ObjFanoutNum(m), 2 );
    EXPECT_EQ( (const void *)Abc_ObjFanout(m, 0), (const void *)n1 );
    EXPECT_EQ( (const void *)Abc_ObjFanout(m, 1), (const void *)n2 );

    Vec_Ptr_t * vSuper = Vec_PtrAlloc( 8 );

    // default flags: the shared gate is a leaf
    int RetValue = Abc_NodeBalanceCone_rec( n1, vSuper, 1, 0, 0 );
    EXPECT_EQ( RetValue, 0 );
    EXPECT_EQ( Vec_PtrSize( vSuper ), 2 );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vSuper, 0 ), (const void *)c );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vSuper, 1 ), (const void *)m );
    EXPECT_EQ( (int)m->fMarkB, 1 );
    EXPECT_EQ( (int)a->fMarkB, 0 );
    BalTest_UnmarkAndClear( vSuper );

    // fDuplicate (option -d): the walk crosses the shared gate
    RetValue = Abc_NodeBalanceCone_rec( n1, vSuper, 1, 1, 0 );
    EXPECT_EQ( RetValue, 0 );
    EXPECT_EQ( Vec_PtrSize( vSuper ), 3 );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vSuper, 0 ), (const void *)c );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vSuper, 1 ), (const void *)a );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vSuper, 2 ), (const void *)b );
    EXPECT_EQ( (int)m->fMarkB, 0 );
    BalTest_UnmarkAndClear( vSuper );

    // fSelective (option -s): the same walk, the same result
    RetValue = Abc_NodeBalanceCone_rec( n1, vSuper, 1, 0, 1 );
    EXPECT_EQ( RetValue, 0 );
    EXPECT_EQ( Vec_PtrSize( vSuper ), 3 );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vSuper, 1 ), (const void *)a );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vSuper, 2 ), (const void *)b );
    BalTest_UnmarkAndClear( vSuper );

    Vec_PtrFree( vSuper );
    Abc_NtkDelete( pNtk );
}

/*!
  \brief Step 3 of balancing: the return value 1, a literal reached twice
  (Abc_NodeBalanceCone_rec).

  The walk remembers every literal it collected through fMarkB. Meeting a
  marked node again means the same literal was reached twice. That happens
  because x & x = x: (a & b) & (a & c) is the 3-input AND a & b & c. The
  literal is not pushed a second time, and 1 travels up the recursion
  (abcBalance.c:377 returns RetValue1 || RetValue2). The walk is not cut
  short: c, which comes after the second a, is still collected.

  n2 = (a & b) & (a & c)    the repeat is found in the second branch
  n3 = n2 & (d & e)         the same repeat, now in the first branch
*/
TEST(BalTest, ConeRecReportsRepeatedLiteral) {
    Abc_Ntk_t * pNtk = Abc_NtkAlloc( ABC_NTK_STRASH, ABC_FUNC_AIG, 1 );
    Abc_Aig_t * pMan = (Abc_Aig_t *)pNtk->pManFunc;
    Abc_Obj_t * a  = Abc_NtkCreatePi( pNtk );   // Id 1
    Abc_Obj_t * b  = Abc_NtkCreatePi( pNtk );   // Id 2
    Abc_Obj_t * c  = Abc_NtkCreatePi( pNtk );   // Id 3
    Abc_Obj_t * d  = Abc_NtkCreatePi( pNtk );   // Id 4
    Abc_Obj_t * e  = Abc_NtkCreatePi( pNtk );   // Id 5
    Abc_Obj_t * n1 = Abc_AigAnd( pMan, a, b );   // Id 6, level 1
    Abc_Obj_t * m  = Abc_AigAnd( pMan, a, c );   // Id 7, level 1
    Abc_Obj_t * n2 = Abc_AigAnd( pMan, n1, m );  // Id 8, level 2:  (a & b) & (a & c)
    Abc_Obj_t * m2 = Abc_AigAnd( pMan, d, e );   // Id 9, level 1
    Abc_Obj_t * n3 = Abc_AigAnd( pMan, n2, m2 ); // Id 10, level 3: n2 & (d & e)

    Vec_Ptr_t * vSuper = Vec_PtrAlloc( 8 );

    // the repeat is found in the second branch of n2
    int RetValue = Abc_NodeBalanceCone_rec( n2, vSuper, 1, 0, 0 );
    EXPECT_EQ( RetValue, 1 );
    // a is kept once; c is still collected after the repeat was found
    EXPECT_EQ( Vec_PtrSize( vSuper ), 3 );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vSuper, 0 ), (const void *)a );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vSuper, 1 ), (const void *)b );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vSuper, 2 ), (const void *)c );
    EXPECT_EQ( (int)a->fMarkB, 1 );
    EXPECT_EQ( (int)b->fMarkB, 1 );
    EXPECT_EQ( (int)c->fMarkB, 1 );
    // n1 and m were crossed, not collected
    EXPECT_EQ( (int)n1->fMarkB, 0 );
    EXPECT_EQ( (int)m->fMarkB, 0 );
    BalTest_UnmarkAndClear( vSuper );

    // the same repeat, now in the first branch of n3; the second branch is clean
    RetValue = Abc_NodeBalanceCone_rec( n3, vSuper, 1, 0, 0 );
    EXPECT_EQ( RetValue, 1 );
    EXPECT_EQ( Vec_PtrSize( vSuper ), 5 );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vSuper, 3 ), (const void *)d );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vSuper, 4 ), (const void *)e );
    BalTest_UnmarkAndClear( vSuper );

    Vec_PtrFree( vSuper );
    Abc_NtkDelete( pNtk );
}

/*!
  \brief Step 4 of balancing: the return value -1, a literal and its
  complement (Abc_NodeBalanceCone_rec).

  Meeting a marked node in the other polarity means the gate ANDs a signal
  with its own negation. Since b & !b = 0, the whole gate is constant 0 and
  the walk returns -1. That verdict also wins over a repeated literal
  (abcBalance.c:374 tests for -1 before the result of step 3 is combined).
  The literal met first is the one kept in the list.

  The contradiction cannot be written directly: structural hashing turns
  a & !a into constant 0 on the spot (abcAig.c:413). So each polarity has to
  arrive through its own gate.

  n2 = (a & b) & (a & !b)    b is met first, then !b
  nb = (c & !d) & (c & d)    !d is met first, then d
*/
TEST(BalTest, ConeRecReportsContradiction) {
    Abc_Ntk_t * pNtk = Abc_NtkAlloc( ABC_NTK_STRASH, ABC_FUNC_AIG, 1 );
    Abc_Aig_t * pMan = (Abc_Aig_t *)pNtk->pManFunc;
    Abc_Obj_t * a  = Abc_NtkCreatePi( pNtk );   // Id 1
    Abc_Obj_t * b  = Abc_NtkCreatePi( pNtk );   // Id 2
    Abc_Obj_t * c  = Abc_NtkCreatePi( pNtk );   // Id 3
    Abc_Obj_t * d  = Abc_NtkCreatePi( pNtk );   // Id 4
    Abc_Obj_t * p  = Abc_AigAnd( pMan, c, Abc_ObjNot(d) );  // Id 5, level 1
    Abc_Obj_t * n1 = Abc_AigAnd( pMan, a, b );              // Id 6, level 1
    Abc_Obj_t * m  = Abc_AigAnd( pMan, a, Abc_ObjNot(b) );  // Id 7, level 1
    Abc_Obj_t * q  = Abc_AigAnd( pMan, c, d );              // Id 8, level 1
    Abc_Obj_t * n2 = Abc_AigAnd( pMan, n1, m );             // Id 9, level 2
    Abc_Obj_t * nb = Abc_AigAnd( pMan, p, q );              // Id 10, level 2

    // a direct contradiction does not survive structural hashing
    EXPECT_EQ( (const void *)Abc_AigAnd( pMan, a, Abc_ObjNot(a) ),
               (const void *)Abc_ObjNot( Abc_AigConst1( pNtk ) ) );

    Vec_Ptr_t * vSuper = Vec_PtrAlloc( 8 );

    // b is met first, then !b
    int RetValue = Abc_NodeBalanceCone_rec( n2, vSuper, 1, 0, 0 );
    EXPECT_EQ( RetValue, -1 );
    EXPECT_EQ( Vec_PtrSize( vSuper ), 2 );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vSuper, 0 ), (const void *)a );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vSuper, 1 ), (const void *)b );
    // b was met again as !b; the mark sits on b itself
    EXPECT_EQ( (int)b->fMarkB, 1 );
    BalTest_UnmarkAndClear( vSuper );

    // !d is met first, then d: the same verdict, the first polarity is kept
    RetValue = Abc_NodeBalanceCone_rec( nb, vSuper, 1, 0, 0 );
    EXPECT_EQ( RetValue, -1 );
    EXPECT_EQ( Vec_PtrSize( vSuper ), 2 );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vSuper, 0 ), (const void *)c );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vSuper, 1 ), (const void *)Abc_ObjNot(d) );
    BalTest_UnmarkAndClear( vSuper );

    Vec_PtrFree( vSuper );
    Abc_NtkDelete( pNtk );
}

/*!
  \brief Step 5 of balancing: the wrapper hands each recursion depth its own
  scratch list (Abc_NodeBalanceCone).

  Abc_NodeBalance_rec works through its list one input at a time and calls
  itself for each input (abcBalance.c:263). Those calls collect lists of
  their own, so every recursion depth needs a list of its own; with a single
  list, a nested walk would wipe the list the caller is still reading. The
  lists live in vStorage, one per depth, chosen by the Level argument.

  The wrapper returns the storage's own list, not a copy. The list is
  emptied at the start of every call, so it holds one walk's result and
  stays valid only until the next call at the same depth. A depth beyond
  the storage makes the storage grow.
*/
TEST(BalTest, ConeUsesOneScratchListPerDepth) {
    Abc_Ntk_t * pNtk = Abc_NtkAlloc( ABC_NTK_STRASH, ABC_FUNC_AIG, 1 );
    Abc_Aig_t * pMan = (Abc_Aig_t *)pNtk->pManFunc;
    Abc_Obj_t * a  = Abc_NtkCreatePi( pNtk );   // Id 1
    Abc_Obj_t * b  = Abc_NtkCreatePi( pNtk );   // Id 2
    Abc_Obj_t * c  = Abc_NtkCreatePi( pNtk );   // Id 3
    Abc_Obj_t * d  = Abc_NtkCreatePi( pNtk );   // Id 4
    Abc_Obj_t * n1 = Abc_AigAnd( pMan, a, b );   // Id 5, level 1
    Abc_Obj_t * n2 = Abc_AigAnd( pMan, n1, c );  // Id 6, level 2
    Abc_Obj_t * n3 = Abc_AigAnd( pMan, n2, d );  // Id 7, level 3

    // the balancer starts with ten scratch lists (abcBalance.c:114)
    Vec_Vec_t * vStorage = Vec_VecStart( 10 );

    // depth 0: the result is the storage's own list for that depth
    Vec_Ptr_t * vNodes = Abc_NodeBalanceCone( n3, vStorage, 0, 0, 0 );
    EXPECT_EQ( (const void *)vNodes, (const void *)Vec_VecEntry( vStorage, 0 ) );
    EXPECT_EQ( Vec_PtrSize( vNodes ), 4 );
    EXPECT_EQ( Vec_VecSize( vStorage ), 10 );

    // the list is emptied before every walk: a smaller gate replaces the content
    Vec_Ptr_t * vAgain = Abc_NodeBalanceCone( n1, vStorage, 0, 0, 0 );
    EXPECT_EQ( (const void *)vAgain, (const void *)vNodes );
    EXPECT_EQ( Vec_PtrSize( vNodes ), 2 );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vNodes, 0 ), (const void *)a );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vNodes, 1 ), (const void *)b );

    // another depth has a list of its own; the first one is left alone
    Vec_Ptr_t * vDeep = Abc_NodeBalanceCone( n2, vStorage, 2, 0, 0 );
    EXPECT_NE( (const void *)vDeep, (const void *)vNodes );
    EXPECT_EQ( (const void *)vDeep, (const void *)Vec_VecEntry( vStorage, 2 ) );
    EXPECT_EQ( Vec_PtrSize( vDeep ), 3 );
    EXPECT_EQ( Vec_PtrSize( vNodes ), 2 );

    // a depth beyond the storage makes it grow to hold that depth
    Vec_Ptr_t * vFar = Abc_NodeBalanceCone( n3, vStorage, 12, 0, 0 );
    EXPECT_EQ( Vec_VecSize( vStorage ), 13 );
    EXPECT_EQ( (const void *)vFar, (const void *)Vec_VecEntry( vStorage, 12 ) );
    EXPECT_EQ( Vec_PtrSize( vFar ), 4 );
    EXPECT_EQ( Vec_PtrSize( Vec_VecEntry( vStorage, 10 ) ), 0 );
    EXPECT_EQ( Vec_PtrSize( Vec_VecEntry( vStorage, 11 ) ), 0 );

    Vec_VecFree( vStorage );
    Abc_NtkDelete( pNtk );
}

/*!
  \brief Step 5 of balancing, continued: what the wrapper does around the
  walk (Abc_NodeBalanceCone).

  The raw walk leaves two things for its caller: the marks it set and its
  return value. The wrapper clears the marks, and passes on only the -1.
  A contradiction comes back as an empty list, which the balancer later
  turns into constant 0. The 1 of a repeated literal is not passed on: the
  list already holds the literal once, which is all the balancer needs.
  The two duplication flags are forwarded to the walk unchanged.

  n2 = (a & b) & (a & c)     a repeated literal
  n3 = (c & d) & (c & !d)    a contradiction
  r  = (a & c) & d           created late; from then on a & c is shared
*/
TEST(BalTest, ConeCleansUpAndEmptiesOnContradiction) {
    Abc_Ntk_t * pNtk = Abc_NtkAlloc( ABC_NTK_STRASH, ABC_FUNC_AIG, 1 );
    Abc_Aig_t * pMan = (Abc_Aig_t *)pNtk->pManFunc;
    Abc_Obj_t * a  = Abc_NtkCreatePi( pNtk );   // Id 1
    Abc_Obj_t * b  = Abc_NtkCreatePi( pNtk );   // Id 2
    Abc_Obj_t * c  = Abc_NtkCreatePi( pNtk );   // Id 3
    Abc_Obj_t * d  = Abc_NtkCreatePi( pNtk );   // Id 4
    Abc_Obj_t * n1 = Abc_AigAnd( pMan, a, b );              // Id 5, level 1
    Abc_Obj_t * m  = Abc_AigAnd( pMan, a, c );              // Id 6, level 1
    Abc_Obj_t * n2 = Abc_AigAnd( pMan, n1, m );             // Id 7, level 2
    Abc_Obj_t * p1 = Abc_AigAnd( pMan, c, d );              // Id 8, level 1
    Abc_Obj_t * p2 = Abc_AigAnd( pMan, c, Abc_ObjNot(d) );  // Id 9, level 1
    Abc_Obj_t * n3 = Abc_AigAnd( pMan, p1, p2 );            // Id 10, level 2

    Vec_Vec_t * vStorage = Vec_VecStart( 10 );

    // a repeated literal: the list is passed on as it is, and no mark is left
    Vec_Ptr_t * vNodes = Abc_NodeBalanceCone( n2, vStorage, 0, 0, 0 );
    EXPECT_EQ( Vec_PtrSize( vNodes ), 3 );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vNodes, 0 ), (const void *)a );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vNodes, 2 ), (const void *)c );
    EXPECT_EQ( (int)a->fMarkB, 0 );
    EXPECT_EQ( (int)b->fMarkB, 0 );
    EXPECT_EQ( (int)c->fMarkB, 0 );

    // a contradiction: an empty list, and again no mark is left
    vNodes = Abc_NodeBalanceCone( n3, vStorage, 0, 0, 0 );
    EXPECT_EQ( Vec_PtrSize( vNodes ), 0 );
    EXPECT_EQ( (int)c->fMarkB, 0 );
    EXPECT_EQ( (int)d->fMarkB, 0 );

    // from here on a & c is shared by n2 and r
    Abc_Obj_t * r = Abc_AigAnd( pMan, m, d );               // Id 11, level 2
    ASSERT_EQ( Abc_ObjFanoutNum(m), 2 );
    EXPECT_EQ( (const void *)Abc_ObjFanout(m, 1), (const void *)r );

    // default flags: the shared gate a & c is an input of its own
    vNodes = Abc_NodeBalanceCone( n2, vStorage, 0, 0, 0 );
    EXPECT_EQ( Vec_PtrSize( vNodes ), 3 );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vNodes, 2 ), (const void *)m );

    // fDuplicate reaches the walk: the shared gate is opened
    vNodes = Abc_NodeBalanceCone( n2, vStorage, 0, 1, 0 );
    EXPECT_EQ( Vec_PtrSize( vNodes ), 3 );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vNodes, 2 ), (const void *)c );

    Vec_VecFree( vStorage );
    Abc_NtkDelete( pNtk );
}

/*!
  \brief Step 6 of balancing: the core, Abc_NodeBalance_rec, rebuilds a
  chained AND gate as a balanced tree.

  This is the function that does the balancing. For the gate it is given:
  (1) if the gate was rebuilt already, it returns the remembered result
      (abcBalance.c:249);
  (2) it collects the inputs of the gate (abcBalance.c:254);
  (3) it rebuilds every input that is a gate of its own, by calling itself,
      and puts the inversion bit back (abcBalance.c:261-265);
  (4) it sorts the inputs by arrival level, latest first (abcBalance.c:269);
  (5) it repeatedly takes the two earliest inputs, ANDs them, and puts the
      result back in level order, until one node is left (abcBalance.c:272-282);
  (6) it remembers the result in pCopy and releases the scratch list
      (abcBalance.c:284-287).

  The balancer always builds into a fresh network with the same inputs and
  outputs, which Abc_NtkStartFrom creates. The inputs have their pCopy there
  from the start, which is what stops the recursion.

  d & (c & (a & b)), a chain of 3 gates at level 3, becomes (a & b) & (c & d),
  a tree of 3 gates at level 2. The pairing is fixed by the sort, which puts
  the largest object Id first among equal levels: d, c, b, a. So a and b are
  the two earliest when the first pair is taken, and c and d for the second.
*/
TEST(BalTest, BalanceRecRebuildsChainAsTree) {
    Abc_Ntk_t * pNtk = Abc_NtkAlloc( ABC_NTK_STRASH, ABC_FUNC_AIG, 1 );
    Abc_Aig_t * pMan = (Abc_Aig_t *)pNtk->pManFunc;
    Abc_Obj_t * a  = Abc_NtkCreatePi( pNtk );   // Id 1
    Abc_Obj_t * b  = Abc_NtkCreatePi( pNtk );   // Id 2
    Abc_Obj_t * c  = Abc_NtkCreatePi( pNtk );   // Id 3
    Abc_Obj_t * d  = Abc_NtkCreatePi( pNtk );   // Id 4
    Abc_Obj_t * n1 = Abc_AigAnd( pMan, a, b );   // Id 5, level 1
    Abc_Obj_t * n2 = Abc_AigAnd( pMan, n1, c );  // Id 6, level 2
    Abc_Obj_t * n3 = Abc_AigAnd( pMan, n2, d );  // Id 7, level 3

    // the fresh network the balancer builds into (abcBalance.c:65)
    Abc_Ntk_t * pNtkNew = Abc_NtkStartFrom( pNtk, ABC_NTK_STRASH, ABC_FUNC_AIG );
    Vec_Vec_t * vStorage = Vec_VecStart( 10 );

    // fUpdateLevel = 1 is the default of the balance command
    Abc_Obj_t * pRoot = Abc_NodeBalance_rec( pNtkNew, n3, vStorage, 0, 0, 0, 1 );
    ASSERT_NE( pRoot, nullptr );

    // the result is a plain node of the new network, remembered as the copy of n3
    EXPECT_FALSE( Abc_ObjIsComplement( pRoot ) );
    EXPECT_EQ( (const void *)Abc_ObjNtk( pRoot ), (const void *)pNtkNew );
    EXPECT_EQ( (const void *)n3->pCopy, (const void *)pRoot );
    // level 3 became level 2, with the same number of gates
    EXPECT_EQ( (int)pRoot->Level, 2 );
    EXPECT_EQ( Abc_NtkNodeNum( pNtkNew ), 3 );

    // the tree is (a & b) & (c & d)
    Abc_Obj_t * pLeft  = Abc_ObjFanin0( pRoot );
    Abc_Obj_t * pRight = Abc_ObjFanin1( pRoot );
    EXPECT_EQ( (int)pLeft->Level, 1 );
    EXPECT_EQ( (int)pRight->Level, 1 );
    EXPECT_EQ( (const void *)Abc_ObjFanin0( pLeft ),  (const void *)a->pCopy );
    EXPECT_EQ( (const void *)Abc_ObjFanin1( pLeft ),  (const void *)b->pCopy );
    EXPECT_EQ( (const void *)Abc_ObjFanin0( pRight ), (const void *)c->pCopy );
    EXPECT_EQ( (const void *)Abc_ObjFanin1( pRight ), (const void *)d->pCopy );
    EXPECT_EQ( Abc_ObjFaninC0( pRoot ) + Abc_ObjFaninC1( pRoot ), 0 );
    EXPECT_EQ( Abc_ObjFaninC0( pLeft ) + Abc_ObjFaninC1( pLeft ), 0 );
    EXPECT_EQ( Abc_ObjFaninC0( pRight ) + Abc_ObjFaninC1( pRight ), 0 );

    // the inputs were copied up front by Abc_NtkStartFrom, which is the base
    // case of the recursion: for an input the function only returns its copy
    EXPECT_EQ( (const void *)a->pCopy, (const void *)Abc_NtkPi( pNtkNew, 0 ) );
    EXPECT_EQ( (const void *)Abc_NodeBalance_rec( pNtkNew, a, vStorage, 1, 0, 0, 1 ),
               (const void *)a->pCopy );

    // n1 and n2 were crossed by the walk, so they are not rebuilt as such
    EXPECT_EQ( n1->pCopy, nullptr );
    EXPECT_EQ( n2->pCopy, nullptr );

    // the remembered result is returned again, and nothing more is built
    Abc_Obj_t * pAgain = Abc_NodeBalance_rec( pNtkNew, n3, vStorage, 0, 0, 0, 1 );
    EXPECT_EQ( (const void *)pAgain, (const void *)pRoot );
    EXPECT_EQ( Abc_NtkNodeNum( pNtkNew ), 3 );

    // the scratch list of depth 0 is released for the next gate
    EXPECT_EQ( Vec_PtrSize( Vec_VecEntry( vStorage, 0 ) ), 0 );

    Vec_VecFree( vStorage );
    Abc_NtkDelete( pNtkNew );
    Abc_NtkDelete( pNtk );
}

/*!
  \brief Step 7 of balancing: the sort key, Abc_NodeCompareLevelsDecrease.

  After the inputs of a gate were rebuilt, the core function sorts them
  (abcBalance.c:269). The order is "latest first": the input with the
  highest arrival level goes to the front and the earliest to the end.
  The merge loop then takes the two earliest from the end.

  Inputs of the same level are ordered by object Id, largest first. That
  makes the order total, so a gate is always rebuilt the same way, and it
  decides which two inputs of equal level are paired first: the two with
  the smallest Id.

  The levels are set by hand here. The comparator reads nothing else.
*/
TEST(BalTest, CompareLevelsDecreaseSortsLatestFirst) {
    Abc_Ntk_t * pNtk = Abc_NtkAlloc( ABC_NTK_STRASH, ABC_FUNC_AIG, 1 );
    Abc_Obj_t * a = Abc_NtkCreatePi( pNtk );   // Id 1
    Abc_Obj_t * b = Abc_NtkCreatePi( pNtk );   // Id 2
    Abc_Obj_t * c = Abc_NtkCreatePi( pNtk );   // Id 3
    Abc_Obj_t * d = Abc_NtkCreatePi( pNtk );   // Id 4
    Abc_Obj_t * e = Abc_NtkCreatePi( pNtk );   // Id 5
    a->Level = 0;
    b->Level = 0;
    c->Level = 3;
    d->Level = 1;
    e->Level = 1;

    // a negative result puts the first argument first
    EXPECT_EQ( Abc_NodeCompareLevelsDecrease( &c, &a ), -1 );   // level 3 before level 0
    EXPECT_EQ( Abc_NodeCompareLevelsDecrease( &a, &c ),  1 );
    EXPECT_EQ( Abc_NodeCompareLevelsDecrease( &a, &b ),  1 );   // same level: b has the larger Id
    EXPECT_EQ( Abc_NodeCompareLevelsDecrease( &b, &a ), -1 );
    EXPECT_EQ( Abc_NodeCompareLevelsDecrease( &e, &d ), -1 );
    EXPECT_EQ( Abc_NodeCompareLevelsDecrease( &a, &a ),  0 );
    // the inversion bit does not take part
    Abc_Obj_t * notA = Abc_ObjNot( a );
    EXPECT_EQ( Abc_NodeCompareLevelsDecrease( &notA, &b ), 1 );

    // the sort of the core function on these five inputs
    Vec_Ptr_t * vOrder = Vec_PtrAlloc( 8 );
    Vec_PtrPush( vOrder, a );
    Vec_PtrPush( vOrder, b );
    Vec_PtrPush( vOrder, c );
    Vec_PtrPush( vOrder, d );
    Vec_PtrPush( vOrder, e );
    Vec_PtrSort( vOrder, (int (*)(const void *, const void *))Abc_NodeCompareLevelsDecrease );
    EXPECT_EQ( Vec_PtrSize( vOrder ), 5 );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vOrder, 0 ), (const void *)c );   // level 3
    EXPECT_EQ( (const void *)Vec_PtrEntry( vOrder, 1 ), (const void *)e );   // level 1, Id 5
    EXPECT_EQ( (const void *)Vec_PtrEntry( vOrder, 2 ), (const void *)d );   // level 1, Id 4
    EXPECT_EQ( (const void *)Vec_PtrEntry( vOrder, 3 ), (const void *)b );   // level 0, Id 2
    EXPECT_EQ( (const void *)Vec_PtrEntry( vOrder, 4 ), (const void *)a );   // level 0, Id 1

    Vec_PtrFree( vOrder );
    Abc_NtkDelete( pNtk );
}

/*!
  \brief Step 7 of balancing, continued: the ordered insertion,
  Abc_VecObjPushUniqueOrderByLevel.

  Each round of the merge loop takes the two earliest inputs out of the
  sorted list, ANDs them, and puts the new gate back (abcBalance.c:279-281).
  This function does the putting back, so that the list stays "latest first"
  without a second sort. It appends the gate and moves it left for as long
  as its level is strictly greater than that of its left neighbour. A gate
  of the same level stops to the right of the gates already there, so it is
  the next one to be taken. A gate that is in the list already is not added
  a second time.

  The levels are set by hand here. The function reads nothing else.
*/
TEST(BalTest, PushUniqueOrderByLevelKeepsLatestFirst) {
    Abc_Ntk_t * pNtk = Abc_NtkAlloc( ABC_NTK_STRASH, ABC_FUNC_AIG, 1 );
    Abc_Obj_t * a = Abc_NtkCreatePi( pNtk );   // Id 1
    Abc_Obj_t * b = Abc_NtkCreatePi( pNtk );   // Id 2
    Abc_Obj_t * c = Abc_NtkCreatePi( pNtk );   // Id 3
    Abc_Obj_t * d = Abc_NtkCreatePi( pNtk );   // Id 4
    Abc_Obj_t * e = Abc_NtkCreatePi( pNtk );   // Id 5
    Abc_Obj_t * f = Abc_NtkCreatePi( pNtk );   // Id 6
    Abc_Obj_t * g = Abc_NtkCreatePi( pNtk );   // Id 7
    Abc_Obj_t * h = Abc_NtkCreatePi( pNtk );   // Id 8
    Abc_Obj_t * i = Abc_NtkCreatePi( pNtk );   // Id 9
    a->Level = 0;
    b->Level = 0;
    c->Level = 3;
    d->Level = 1;
    e->Level = 1;
    f->Level = 2;
    g->Level = 1;
    h->Level = 4;
    i->Level = 0;

    // the sorted order of the previous test
    Vec_Ptr_t * vOrder = Vec_PtrAlloc( 16 );
    Vec_PtrPush( vOrder, c );
    Vec_PtrPush( vOrder, e );
    Vec_PtrPush( vOrder, d );
    Vec_PtrPush( vOrder, b );
    Vec_PtrPush( vOrder, a );

    // level 2 moves left past everything at levels 0 and 1
    Abc_VecObjPushUniqueOrderByLevel( vOrder, f );
    EXPECT_EQ( Vec_PtrSize( vOrder ), 6 );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vOrder, 1 ), (const void *)f );

    // level 1 stops behind the gates already at level 1
    Abc_VecObjPushUniqueOrderByLevel( vOrder, g );
    EXPECT_EQ( Vec_PtrSize( vOrder ), 7 );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vOrder, 4 ), (const void *)g );

    // a gate that is in the list already is left alone
    Abc_VecObjPushUniqueOrderByLevel( vOrder, f );
    EXPECT_EQ( Vec_PtrSize( vOrder ), 7 );

    // the highest level moves to the front, the lowest stays at the end
    Abc_VecObjPushUniqueOrderByLevel( vOrder, h );
    Abc_VecObjPushUniqueOrderByLevel( vOrder, i );
    EXPECT_EQ( Vec_PtrSize( vOrder ), 9 );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vOrder, 0 ), (const void *)h );
    EXPECT_EQ( (const void *)Vec_PtrEntry( vOrder, 8 ), (const void *)i );

    // the whole list, latest first
    const void * pExpected[9] = {
        (const void *)h, (const void *)c, (const void *)f, (const void *)e, (const void *)d,
        (const void *)g, (const void *)b, (const void *)a, (const void *)i
    };
    for ( int k = 0; k < 9; k++ )
        EXPECT_EQ( (const void *)Vec_PtrEntry( vOrder, k ), pExpected[k] ) << "position " << k;

    Vec_PtrFree( vOrder );
    Abc_NtkDelete( pNtk );
}

/*!
  \brief Step 7 of balancing, continued: the core function re-arranges the
  inputs by arrival level (Abc_NodeBalance_rec).

  x = p1 & ... & p8 is shared with another gate, so for the gate g4 below
  it is one input. Balancing x on its own gives it level 3, the best 8
  inputs can do. When g4 is balanced, its inputs therefore arrive as x at
  level 3 and a, b, c, d at level 0.

  g4 = d & (c & (b & (a & x))) is stored as a chain that starts with x.
  The sort puts x at the front and the four early inputs at the end, and
  the merge loop pairs the early inputs before x is used: (a & b), (c & d),
  those two together at level 2, and x on top. A gate is ready one level
  after its latest input, so g4 ends at level 4, one level above x. In the
  old network it was at level 11.

  The new gates are created in that order, from the earliest pair upwards.
*/
TEST(BalTest, BalanceRecPairsEarliestInputsFirst) {
    Abc_Ntk_t * pNtk = Abc_NtkAlloc( ABC_NTK_STRASH, ABC_FUNC_AIG, 1 );
    Abc_Aig_t * pMan = (Abc_Aig_t *)pNtk->pManFunc;
    Abc_Obj_t * p[8], * a, * b, * c, * d, * e, * x, * w, * g1, * g2, * g3, * g4;
    int i;
    for ( i = 0; i < 8; i++ )
        p[i] = Abc_NtkCreatePi( pNtk );         // Ids 1 to 8
    a = Abc_NtkCreatePi( pNtk );                // Id 9
    b = Abc_NtkCreatePi( pNtk );                // Id 10
    c = Abc_NtkCreatePi( pNtk );                // Id 11
    d = Abc_NtkCreatePi( pNtk );                // Id 12
    e = Abc_NtkCreatePi( pNtk );                // Id 13
    x = p[0];
    for ( i = 1; i < 8; i++ )
        x = Abc_AigAnd( pMan, x, p[i] );        // a chain of 7 gates: x ends at level 7
    w  = Abc_AigAnd( pMan, x, e );              // a second user of x, which makes x shared
    g1 = Abc_AigAnd( pMan, x, a );              // level 8
    g2 = Abc_AigAnd( pMan, g1, b );             // level 9
    g3 = Abc_AigAnd( pMan, g2, c );             // level 10
    g4 = Abc_AigAnd( pMan, g3, d );             // level 11
    // x has the two users w and g1
    ASSERT_EQ( Abc_ObjFanoutNum( x ), 2 );
    EXPECT_EQ( (const void *)Abc_ObjFanout( x, 0 ), (const void *)w );
    EXPECT_EQ( (const void *)Abc_ObjFanout( x, 1 ), (const void *)g1 );
    ASSERT_EQ( (int)x->Level, 7 );
    ASSERT_EQ( (int)g4->Level, 11 );

    Abc_Ntk_t * pNtkNew = Abc_NtkStartFrom( pNtk, ABC_NTK_STRASH, ABC_FUNC_AIG );
    Vec_Vec_t * vStorage = Vec_VecStart( 10 );

    Abc_Obj_t * pRoot = Abc_NodeBalance_rec( pNtkNew, g4, vStorage, 0, 0, 0, 1 );
    ASSERT_NE( pRoot, nullptr );

    // x was rebuilt first, on its own: 8 inputs give 7 gates and level 3
    Abc_Obj_t * pX = Abc_ObjRegular( x->pCopy );
    ASSERT_NE( pX, nullptr );
    EXPECT_EQ( (int)pX->Level, 3 );
    EXPECT_EQ( Abc_NtkNodeNum( pNtkNew ), 11 );     // 7 gates for x, 4 for g4

    // the tree of g4 is x & ((a & b) & (c & d)). The root sits on top of x,
    // one level later: the earliest this output can be ready
    EXPECT_EQ( (int)pRoot->Level, 4 );
    EXPECT_EQ( (const void *)Abc_ObjFanin0( pRoot ), (const void *)pX );
    Abc_Obj_t * pPair = Abc_ObjFanin1( pRoot );
    Abc_Obj_t * pAB = Abc_ObjFanin0( pPair );
    Abc_Obj_t * pCD = Abc_ObjFanin1( pPair );
    EXPECT_EQ( (int)pPair->Level, 2 );
    EXPECT_EQ( (int)pAB->Level, 1 );
    EXPECT_EQ( (int)pCD->Level, 1 );
    EXPECT_EQ( (const void *)Abc_ObjFanin0( pAB ), (const void *)a->pCopy );
    EXPECT_EQ( (const void *)Abc_ObjFanin1( pAB ), (const void *)b->pCopy );
    EXPECT_EQ( (const void *)Abc_ObjFanin0( pCD ), (const void *)c->pCopy );
    EXPECT_EQ( (const void *)Abc_ObjFanin1( pCD ), (const void *)d->pCopy );

    // the gates of g4 were created from the earliest pair upwards, after those of x
    EXPECT_LT( pX->Id, pAB->Id );
    EXPECT_LT( pAB->Id, pCD->Id );
    EXPECT_LT( pCD->Id, pPair->Id );
    EXPECT_LT( pPair->Id, pRoot->Id );

    Vec_VecFree( vStorage );
    Abc_NtkDelete( pNtkNew );
    Abc_NtkDelete( pNtk );
}

ABC_NAMESPACE_IMPL_END
