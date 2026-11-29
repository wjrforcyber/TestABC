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

ABC_NAMESPACE_IMPL_END
