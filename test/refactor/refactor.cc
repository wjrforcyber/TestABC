#include "gtest/gtest.h"

#include "base/abc/abc.h"
#include "misc/util/abc_namespaces.h"

// abcRefactor.c has no internal header: Abc_ManRef_t is defined in the .c file
// (abcRefactor.c:33-64) and Abc_NodeRefactor is not declared in abc.h. The
// only way to unit-test them is to compile the file into this test binary.
// - Namespace build: include it unwrapped. The file opens namespace
//   ABC_NAMESPACE itself; wrapping it would nest the functions one level
//   deeper, into ABC_NAMESPACE::ABC_NAMESPACE, where the tests cannot see them.
// - Default build: wrap it in extern "C", so its symbols match libabc.
#if defined(ABC_NAMESPACE)
#include "base/abci/abcRefactor.c"
#elif defined(__cplusplus)
extern "C" {
#include "base/abci/abcRefactor.c"
}
#else
#include "base/abci/abcRefactor.c"
#endif

ABC_NAMESPACE_IMPL_START

// The cone of step 1 with one more gate on top, used from step 2 on:
//
//     n1 = a & b            Id 3, level 1
//     n2 = !a & !b          Id 4, level 1
//     n3 = n1 & !n2         Id 5, level 2   = a & b
//     n4 = !n2 & n3         Id 6, level 3   = a & b
//
// The four gates cover the four ways the two edges of an AND can be
// complemented, and n2 feeds two of them.
struct RefactorTest_Cone {
    Abc_Ntk_t * pNtk;
    Abc_Obj_t * a, * b;                  // primary inputs, Ids 1 and 2
    Abc_Obj_t * n1, * n2, * n3, * n4;
};

static RefactorTest_Cone RefactorTest_NewCone()
{
    RefactorTest_Cone Cone;
    Cone.pNtk = Abc_NtkAlloc( ABC_NTK_STRASH, ABC_FUNC_AIG, 1 );
    Abc_Aig_t * pMan = (Abc_Aig_t *)Cone.pNtk->pManFunc;
    Cone.a  = Abc_NtkCreatePi( Cone.pNtk );                                   // Id 1
    Cone.b  = Abc_NtkCreatePi( Cone.pNtk );                                   // Id 2
    Cone.n1 = Abc_AigAnd( pMan, Cone.a, Cone.b );                             // Id 3, level 1
    Cone.n2 = Abc_AigAnd( pMan, Abc_ObjNot(Cone.a), Abc_ObjNot(Cone.b) );     // Id 4, level 1
    Cone.n3 = Abc_AigAnd( pMan, Cone.n1, Abc_ObjNot(Cone.n2) );               // Id 5, level 2
    Cone.n4 = Abc_AigAnd( pMan, Abc_ObjNot(Cone.n2), Cone.n3 );               // Id 6, level 3
    Abc_ObjAddFanin( Abc_NtkCreatePo( Cone.pNtk ), Cone.n4 );
    return Cone;
}

// Abc_NodeConeTruth leaves the pointer to a node's truth table in pCopy, a
// field declared as Abc_Obj_t *. This reads the first 64-bit word of that
// table, so that the cast stays out of the tests.
static word RefactorTest_Word0( Abc_Obj_t * pObj )
{
    return ( (word *)pObj->pCopy )[0];
}

// The truth table of pRoot over the leaves vLeaves, computed with the same
// six arguments Abc_NodeRefactor passes (abcRefactor.c:172).
static word * RefactorTest_ConeTruth( Abc_ManRef_t * pManRef, Abc_Obj_t * pRoot, Vec_Ptr_t * vLeaves )
{
    return Abc_NodeConeTruth( pManRef->vVars, pManRef->vFuncs, Abc_Truth6WordNum( pManRef->nNodeSizeMax ), pRoot, vLeaves, pManRef->vVisited );
}

/*!
  \brief Step 1 of refactoring: one node goes through the whole pipeline
  (Abc_NodeRefactor).

  refactor does not look for a local pattern, as rewrite does. For each node
  it writes down the function of the node's cone as a truth table, builds a
  new implementation of that function from the truth table (a factored form),
  and keeps the new one only if it needs fewer AND gates than the nodes it
  makes removable. Abc_NodeRefactor (abcRefactor.c:152-234) is that pipeline
  for one node. Its input is the node plus its cut (the leaves the truth table
  is built over); its output is a proposal, a Dec_Graph_t, or NULL.

  The cone here is redundant on purpose: (a & b) & (a + b) is just a & b.

      n1 = a & b          level 1
      n2 = !a & !b        level 1   (this is !(a + b))
      n3 = n1 & !n2       level 2   = a & b

  The cut of n3 is [a, b], so the truth table is that of a & b, the factored
  form is one AND gate, and the gain is 3 removable nodes minus 1 node that is
  needed again. Abc_NtkRefactor (abcRefactor.c:357-392) calls the same two
  functions with the same arguments for every node of the network.
*/
TEST(RefactorTest, NodeRefactorCollapsesConeIntoFactoredForm) {
    Abc_Ntk_t * pNtk = Abc_NtkAlloc( ABC_NTK_STRASH, ABC_FUNC_AIG, 1 );
    Abc_Aig_t * pMan = (Abc_Aig_t *)pNtk->pManFunc;
    Abc_Obj_t * a  = Abc_NtkCreatePi( pNtk );   // Id 1
    Abc_Obj_t * b  = Abc_NtkCreatePi( pNtk );   // Id 2
    Abc_Obj_t * n1 = Abc_AigAnd( pMan, a, b );                           // Id 3, level 1: a & b
    Abc_Obj_t * n2 = Abc_AigAnd( pMan, Abc_ObjNot(a), Abc_ObjNot(b) );   // Id 4, level 1: !a & !b
    Abc_Obj_t * n3 = Abc_AigAnd( pMan, n1, Abc_ObjNot(n2) );             // Id 5, level 2: n1 & !n2
    Abc_ObjAddFanin( Abc_NtkCreatePo( pNtk ), n3 );

    // the same two managers and limits as Abc_NtkRefactor (abcRefactor.c:346-348)
    Abc_ManCut_t * pManCut = Abc_NtkManCutStart( 10, 16, 2, 1000 );
    Abc_ManRef_t * pManRef = Abc_NtkManRefStart( 10, 16, 0, 0 );
    pManRef->vLeaves = Abc_NtkManCutReadCutLarge( pManCut );

    // the cut is the second input of the core function (abcRefactor.c:374).
    // Both ANDs are opened and the primary inputs are left. How the cut is
    // chosen is a later step; here it is only pinned down as a precondition.
    Vec_Ptr_t * vFanins = Abc_NodeFindCut( pManCut, n3, 0 );
    ASSERT_EQ( Vec_PtrSize( vFanins ), 2 );
    ASSERT_EQ( (const void *)Vec_PtrEntry( vFanins, 0 ), (const void *)a );
    ASSERT_EQ( (const void *)Vec_PtrEntry( vFanins, 1 ), (const void *)b );

    // nMinSaved = 1, as the command defaults to (abcRewrite.c:1019).
    // fUpdateLevel = 0: with 1 the function asks for the required level of the
    // node, which asserts unless Abc_NtkStartReverseLevels ran before
    // (abcTiming.c:1311), as Abc_NtkRefactor does (abcRefactor.c:350-351).
    // That level constraint is a later step.
    Dec_Graph_t * pFForm = Abc_NodeRefactor( pManRef, n3, vFanins, 1, 0, 0, 0, 0 );

    // the proposal: one AND gate over the two leaves, taken positive, and the
    // root of the graph points at that gate
    ASSERT_NE( pFForm, nullptr );
    EXPECT_EQ( Dec_GraphLeaveNum( pFForm ), 2 );
    EXPECT_EQ( Dec_GraphNodeNum( pFForm ), 1 );
    EXPECT_EQ( pFForm->nSize, 3 );
    EXPECT_EQ( Dec_GraphIsConst( pFForm ), 0 );
    EXPECT_EQ( pFForm->eRoot.Node, 2 );
    EXPECT_EQ( pFForm->eRoot.fCompl, 0 );
    Dec_Node_t * pGate = Dec_GraphNode( pFForm, 2 );
    EXPECT_EQ( pGate->eEdge0.Node, 0 );
    EXPECT_EQ( pGate->eEdge0.fCompl, 0 );
    EXPECT_EQ( pGate->eEdge1.Node, 1 );
    EXPECT_EQ( pGate->eEdge1.fCompl, 0 );
    EXPECT_EQ( pGate->fNodeOr, 0 );
    // the leaves carry the AIG objects of the cut (abcRefactor.c:199-203)
    EXPECT_EQ( Dec_GraphNode( pFForm, 0 )->pFunc, (const void *)a );
    EXPECT_EQ( Dec_GraphNode( pFForm, 1 )->pFunc, (const void *)b );

    // the accounting read back by the caller (abcRefactor.c:218-220): three
    // nodes can go (n1, n2, n3), one is needed again (a & b), gain 2
    EXPECT_EQ( pManRef->nLastGain, 2 );
    EXPECT_EQ( pManRef->nNodesGained, 2 );
    EXPECT_EQ( pManRef->nNodesRefactored, 1 );
    EXPECT_EQ( pManRef->nNodesConsidered, 1 );

    // it is a proposal only: the network is not touched
    EXPECT_EQ( Abc_NtkNodeNum( pNtk ), 3 );
    EXPECT_EQ( (const void *)Abc_ObjChild0( n3 ), (const void *)n1 );
    EXPECT_EQ( (const void *)Abc_ObjChild1( n3 ), (const void *)Abc_ObjNot(n2) );
    // and it leaves no trace: the fanout counts are as before and no mark stays
    EXPECT_EQ( Abc_ObjFanoutNum( a ), 2 );
    EXPECT_EQ( Abc_ObjFanoutNum( n1 ), 1 );
    EXPECT_EQ( n3->fMarkA, 0 );
    EXPECT_EQ( n3->fMarkB, 0 );

    Dec_GraphFree( pFForm );
    Abc_NtkManCutStop( pManCut );
    Abc_NtkManRefStop( pManRef );
    Abc_NtkDelete( pNtk );
}

/*!
  \brief Step 2 of refactoring: the truth table of the window
  (Abc_NodeConeTruth).

  The first thing Abc_NodeRefactor does is drop the structure of the node's
  window and keep only its function (abcRefactor.c:172). That function is a
  truth table: one bit per assignment of the cut leaves, with leaf 0 in bit 0
  of the row number, leaf 1 in bit 1, and so on. Variable i therefore has the
  fixed table vVars[i]: 0xaaaa... for i = 0 (alternating rows) and 0xcccc...
  for i = 1 (two rows off, two rows on). The four rows repeat across the
  word. 0x8888888888888888 is 1000 in every nibble: 1 only in row 3, where
  a = 1 and b = 1, that is a & b.

  Abc_NodeConeTruth (abcRefactor.c:81-122) fills the table in three moves.
  1. Abc_NodeConeCollect (abcReconv.c:444) walks from the root towards the
     leaves and lists every AND it meets, each once, a node after its fanins.
     fMarkA is the "already listed" flag during the walk; it is cleared after.
  2. Every leaf gets the table of its variable: leaf i takes vVars[i].
  3. Every listed node, in list order, becomes the AND of the tables of its
     two fanins, with an input inverted where the edge into it is complemented.
  Each node keeps the pointer to its own table in pCopy. The return value is
  the table of the root, the last one computed.

  The window is the cone of RefactorTest_NewCone, root n4. A gate is stored
  with the smaller Id as fanin 0 (abcAig.c:327), so fanin 0 of n4 is !n2 and
  the walk meets n2 before n1.
*/
TEST(RefactorTest, ConeTruthBuildsRootTableFromTheCut) {
    RefactorTest_Cone Cone = RefactorTest_NewCone();
    Abc_ManRef_t * pManRef = Abc_NtkManRefStart( 10, 16, 0, 0 );
    int nWordsMax = Abc_Truth6WordNum( pManRef->nNodeSizeMax );   // 16 words for 10 leaves
    // the cut as Abc_NodeRefactor hands it over (abcRefactor.c:172): [a, b]
    Vec_Ptr_t * vLeaves = Vec_PtrAlloc( 2 );
    Vec_PtrPush( vLeaves, Cone.a );
    Vec_PtrPush( vLeaves, Cone.b );

    word * pTruth = Abc_NodeConeTruth( pManRef->vVars, pManRef->vFuncs, nWordsMax, Cone.n4, vLeaves, pManRef->vVisited );

    // 1. the listed nodes: a node after its fanins, fanin 0 first, each once
    ASSERT_EQ( Vec_PtrSize( pManRef->vVisited ), 4 );
    EXPECT_EQ( (const void *)Vec_PtrEntry( pManRef->vVisited, 0 ), (const void *)Cone.n2 );
    EXPECT_EQ( (const void *)Vec_PtrEntry( pManRef->vVisited, 1 ), (const void *)Cone.n1 );
    EXPECT_EQ( (const void *)Vec_PtrEntry( pManRef->vVisited, 2 ), (const void *)Cone.n3 );
    EXPECT_EQ( (const void *)Vec_PtrEntry( pManRef->vVisited, 3 ), (const void *)Cone.n4 );
    // the leaves are not listed, and the "already listed" flag is cleared
    EXPECT_EQ( Cone.a->fMarkA, 0 );
    EXPECT_EQ( Cone.n4->fMarkA, 0 );

    // 2. the leaves carry the tables of their variables
    EXPECT_EQ( RefactorTest_Word0( Cone.a ), 0xaaaaaaaaaaaaaaaa );
    EXPECT_EQ( RefactorTest_Word0( Cone.b ), 0xcccccccccccccccc );

    // 3. one slot per listed node; the node at position i of the walk gets slot i
    ASSERT_EQ( Vec_PtrSize( pManRef->vFuncs ), 4 );
    EXPECT_EQ( (const void *)Cone.n2->pCopy, (const void *)Vec_PtrEntry( pManRef->vFuncs, 0 ) );
    EXPECT_EQ( (const void *)Cone.n1->pCopy, (const void *)Vec_PtrEntry( pManRef->vFuncs, 1 ) );
    EXPECT_EQ( (const void *)Cone.n3->pCopy, (const void *)Vec_PtrEntry( pManRef->vFuncs, 2 ) );
    EXPECT_EQ( (const void *)Cone.n4->pCopy, (const void *)Vec_PtrEntry( pManRef->vFuncs, 3 ) );
    // the tables, one gate for each way the two edges can be complemented
    EXPECT_EQ( RefactorTest_Word0( Cone.n2 ), 0x1111111111111111 );   // !a & !b:  both
    EXPECT_EQ( RefactorTest_Word0( Cone.n1 ), 0x8888888888888888 );   // a & b:    neither
    EXPECT_EQ( RefactorTest_Word0( Cone.n3 ), 0x8888888888888888 );   // n1 & !n2: the second only
    EXPECT_EQ( RefactorTest_Word0( Cone.n4 ), 0x8888888888888888 );   // !n2 & n3: the first only

    // the return value is the root's table, the last one computed
    EXPECT_EQ( (const void *)pTruth, (const void *)Vec_PtrEntry( pManRef->vFuncs, 3 ) );
    EXPECT_EQ( pTruth[0], 0x8888888888888888 );

    Vec_PtrFree( vLeaves );
    Abc_NtkManRefStop( pManRef );
    Abc_NtkDelete( Cone.pNtk );
}

/*!
  \brief Step 2 of refactoring, the storage: a slot of vFuncs belongs to a
  position in the walk, not to a node (Abc_NodeConeTruth).

  vFuncs is a pool of tables. A slot is added while the walk lists more nodes
  than the pool has slots (abcRefactor.c:92-93). No slot is ever removed, so
  the pool is as long as the largest window so far. On every call the node at
  position i of the walk is given slot i, whatever node that is. A table
  reached through pCopy is therefore good only until the next call.
*/
TEST(RefactorTest, ConeTruthSlotsFollowTheWalkPositions) {
    RefactorTest_Cone Cone = RefactorTest_NewCone();
    Abc_ManRef_t * pManRef = Abc_NtkManRefStart( 10, 16, 0, 0 );
    int nWordsMax = Abc_Truth6WordNum( pManRef->nNodeSizeMax );
    Vec_Ptr_t * vLeaves = Vec_PtrAlloc( 2 );
    Vec_PtrPush( vLeaves, Cone.a );
    Vec_PtrPush( vLeaves, Cone.b );

    // the pool starts empty
    ASSERT_EQ( Vec_PtrSize( pManRef->vFuncs ), 0 );

    // the window of step 1 lists three nodes and gets three slots
    Abc_NodeConeTruth( pManRef->vVars, pManRef->vFuncs, nWordsMax, Cone.n3, vLeaves, pManRef->vVisited );
    ASSERT_EQ( Vec_PtrSize( pManRef->vFuncs ), 3 );
    EXPECT_EQ( (const void *)Cone.n1->pCopy, (const void *)Vec_PtrEntry( pManRef->vFuncs, 0 ) );

    // a window with one node more gets one slot more, and slot 0 changes
    // hands: n2 now stands at position 0 and n1 at position 1
    Abc_NodeConeTruth( pManRef->vVars, pManRef->vFuncs, nWordsMax, Cone.n4, vLeaves, pManRef->vVisited );
    ASSERT_EQ( Vec_PtrSize( pManRef->vFuncs ), 4 );
    EXPECT_EQ( (const void *)Cone.n2->pCopy, (const void *)Vec_PtrEntry( pManRef->vFuncs, 0 ) );
    EXPECT_EQ( (const void *)Cone.n1->pCopy, (const void *)Vec_PtrEntry( pManRef->vFuncs, 1 ) );
    EXPECT_EQ( RefactorTest_Word0( Cone.n2 ), 0x1111111111111111 );

    // a smaller window takes the first slots over; the pool does not shrink
    Abc_NodeConeTruth( pManRef->vVars, pManRef->vFuncs, nWordsMax, Cone.n1, vLeaves, pManRef->vVisited );
    EXPECT_EQ( Vec_PtrSize( pManRef->vFuncs ), 4 );
    ASSERT_EQ( Vec_PtrSize( pManRef->vVisited ), 1 );
    EXPECT_EQ( (const void *)Cone.n1->pCopy, (const void *)Vec_PtrEntry( pManRef->vFuncs, 0 ) );
    // n2 still points at slot 0, but slot 0 now holds the table of n1
    EXPECT_EQ( (const void *)Cone.n2->pCopy, (const void *)Vec_PtrEntry( pManRef->vFuncs, 0 ) );
    EXPECT_EQ( RefactorTest_Word0( Cone.n2 ), 0x8888888888888888 );

    Vec_PtrFree( vLeaves );
    Abc_NtkManRefStop( pManRef );
    Abc_NtkDelete( Cone.pNtk );
}

/*!
  \brief Step 3 of refactoring: telling a constant table
  (Abc_NodeConeIsConst0, Abc_NodeConeIsConst1).

  The first thing Abc_NodeRefactor asks of the truth table is whether the
  window is constant (abcRefactor.c:178). Each of the two tests walks the
  64-bit words of the table and stops at the first word that is not all zero
  (IsConst0) or not all one (IsConst1). How many words belong to the table
  follows from the number of leaves alone: one word up to 6 leaves, two from 7
  to 12 (Abc_Truth6WordNum), whatever the array holds beyond that.
*/
TEST(RefactorTest, ConeIsConstScansEveryWord) {
    const word Ones = ~(word)0;            // all 64 bits set
    word Zero[2]    = { 0, 0 };
    word AllOnes[2] = { Ones, Ones };
    word LowZero[2] = { 0, Ones };         // zero in the first word, one in the second
    word LowOne[2]  = { Ones, 0 };
    word And        = 0x8888888888888888;  // a & b, the table of steps 1 and 2

    // one word: all zero, all one, neither
    EXPECT_EQ( Abc_NodeConeIsConst0( Zero, 6 ), 1 );
    EXPECT_EQ( Abc_NodeConeIsConst1( Zero, 6 ), 0 );
    EXPECT_EQ( Abc_NodeConeIsConst0( AllOnes, 6 ), 0 );
    EXPECT_EQ( Abc_NodeConeIsConst1( AllOnes, 6 ), 1 );
    EXPECT_EQ( Abc_NodeConeIsConst0( &And, 2 ), 0 );
    EXPECT_EQ( Abc_NodeConeIsConst1( &And, 2 ), 0 );

    // two words (7 leaves): the second word counts, so no table here is constant
    EXPECT_EQ( Abc_NodeConeIsConst0( LowZero, 7 ), 0 );
    EXPECT_EQ( Abc_NodeConeIsConst1( LowZero, 7 ), 0 );
    EXPECT_EQ( Abc_NodeConeIsConst1( LowOne, 7 ), 0 );
    // one word (6 leaves): the same arrays, and the second word is not looked at
    EXPECT_EQ( Abc_NodeConeIsConst0( LowZero, 6 ), 1 );
    EXPECT_EQ( Abc_NodeConeIsConst1( LowOne, 6 ), 1 );
}

/*!
  \brief Step 3 of refactoring: a constant window skips the refactoring
  (Abc_NodeRefactor, abcRefactor.c:177-184).

  Structural hashing simplifies only what one gate shows it: x & x, x & !x and
  x & 1. A conflict spread over several gates survives. In

      n1 = a & b
      n2 = !a & c
      n3 = n1 & n2        = a & b & !a & c  =  0

  no gate is trivial, yet the window of n3 is the constant 0. The truth table
  makes that visible, because it keeps the values and forgets the structure.

  A constant window needs no replacement at all. So Abc_NodeRefactor returns
  before any refactoring takes place: no cover, no factored form, no cost
  count, and no test against nMinSaved ("always accept the case of constant
  node", abcRefactor.c:177). The gain is the whole MFFC of the node, counted
  by Abc_NodeMffcSize, and the proposal is a constant graph.

  The constant 1 needs a node that is always one without any gate showing it:

      n1 = a & b
      n2 = !a & c         n4 = n1 & n2   = 0
      n3 = !b & c         n5 = n1 & n3   = 0
      n6 = !n4 & !n5      = 1

  nMinSaved is 10 in both calls, above the gain, to show that the bar does not
  apply to a constant window.
*/
TEST(RefactorTest, NodeRefactorTakesConstantShortcut) {
    // ---------- constant 0 ----------
    Abc_Ntk_t * pNtk = Abc_NtkAlloc( ABC_NTK_STRASH, ABC_FUNC_AIG, 1 );
    Abc_Aig_t * pMan = (Abc_Aig_t *)pNtk->pManFunc;
    Abc_Obj_t * a  = Abc_NtkCreatePi( pNtk );   // Id 1
    Abc_Obj_t * b  = Abc_NtkCreatePi( pNtk );   // Id 2
    Abc_Obj_t * c  = Abc_NtkCreatePi( pNtk );   // Id 3
    Abc_Obj_t * n1 = Abc_AigAnd( pMan, a, b );                      // Id 4, level 1
    Abc_Obj_t * n2 = Abc_AigAnd( pMan, Abc_ObjNot(a), c );          // Id 5, level 1
    Abc_Obj_t * n3 = Abc_AigAnd( pMan, n1, n2 );                    // Id 6, level 2
    Abc_ObjAddFanin( Abc_NtkCreatePo( pNtk ), n3 );
    Abc_ManRef_t * pManRef = Abc_NtkManRefStart( 10, 16, 0, 0 );
    Vec_Ptr_t * vLeaves = Vec_PtrAlloc( 3 );    // the cut of n3: [a, b, c]
    Vec_PtrPush( vLeaves, a );
    Vec_PtrPush( vLeaves, b );
    Vec_PtrPush( vLeaves, c );

    // the window of n3 is all zero
    word * pTruth = RefactorTest_ConeTruth( pManRef, n3, vLeaves );
    EXPECT_EQ( pTruth[0], 0 );

    Dec_Graph_t * pFForm = Abc_NodeRefactor( pManRef, n3, vLeaves, 10, 0, 0, 0, 0 );

    // the proposal is the constant-0 graph: no leaves, no gates
    ASSERT_NE( pFForm, nullptr );
    EXPECT_EQ( Dec_GraphIsConst0( pFForm ), 1 );
    EXPECT_EQ( pFForm->nLeaves, 0 );
    EXPECT_EQ( pFForm->nSize, 0 );
    // the gain is the whole MFFC of n3: n1, n2, n3
    EXPECT_EQ( Abc_NodeMffcSize( n3 ), 3 );
    EXPECT_EQ( pManRef->nLastGain, 3 );
    EXPECT_EQ( pManRef->nNodesGained, 3 );
    EXPECT_EQ( pManRef->nNodesRefactored, 1 );
    EXPECT_EQ( pManRef->nNodesConsidered, 1 );
    // nothing was refactored: the cover storage was never used (it holds 2
    // entries after the call of step 1), and the network is as before
    EXPECT_EQ( Vec_IntSize( pManRef->vMemory ), 0 );
    EXPECT_EQ( Abc_NtkNodeNum( pNtk ), 3 );
    EXPECT_EQ( Abc_ObjFanoutNum( a ), 2 );
    EXPECT_EQ( Abc_ObjFanoutNum( n1 ), 1 );

    Dec_GraphFree( pFForm );
    Vec_PtrFree( vLeaves );
    Abc_NtkManRefStop( pManRef );
    Abc_NtkDelete( pNtk );

    // ---------- constant 1 ----------
    pNtk = Abc_NtkAlloc( ABC_NTK_STRASH, ABC_FUNC_AIG, 1 );
    pMan = (Abc_Aig_t *)pNtk->pManFunc;
    a  = Abc_NtkCreatePi( pNtk );   // Id 1
    b  = Abc_NtkCreatePi( pNtk );   // Id 2
    c  = Abc_NtkCreatePi( pNtk );   // Id 3
    n1 = Abc_AigAnd( pMan, a, b );                              // Id 4, level 1
    n2 = Abc_AigAnd( pMan, Abc_ObjNot(a), c );                  // Id 5, level 1
    Abc_Obj_t * n3b = Abc_AigAnd( pMan, Abc_ObjNot(b), c );     // Id 6, level 1
    Abc_Obj_t * n4 = Abc_AigAnd( pMan, n1, n2 );                // Id 7, level 2: 0
    Abc_Obj_t * n5 = Abc_AigAnd( pMan, n1, n3b );               // Id 8, level 2: 0
    Abc_Obj_t * n6 = Abc_AigAnd( pMan, Abc_ObjNot(n4), Abc_ObjNot(n5) );   // Id 9, level 3: 1
    Abc_ObjAddFanin( Abc_NtkCreatePo( pNtk ), n6 );
    pManRef = Abc_NtkManRefStart( 10, 16, 0, 0 );
    vLeaves = Vec_PtrAlloc( 3 );    // the cut of n6: [a, b, c]
    Vec_PtrPush( vLeaves, a );
    Vec_PtrPush( vLeaves, b );
    Vec_PtrPush( vLeaves, c );

    // the window of n6 is all one
    pTruth = RefactorTest_ConeTruth( pManRef, n6, vLeaves );
    EXPECT_EQ( pTruth[0], ~(word)0 );

    pFForm = Abc_NodeRefactor( pManRef, n6, vLeaves, 10, 0, 0, 0, 0 );

    // the proposal is the constant-1 graph; the gain is all six gates
    ASSERT_NE( pFForm, nullptr );
    EXPECT_EQ( Dec_GraphIsConst1( pFForm ), 1 );
    EXPECT_EQ( pFForm->nLeaves, 0 );
    EXPECT_EQ( pFForm->nSize, 0 );
    EXPECT_EQ( Abc_NodeMffcSize( n6 ), 6 );
    EXPECT_EQ( pManRef->nLastGain, 6 );
    EXPECT_EQ( pManRef->nNodesGained, 6 );
    EXPECT_EQ( pManRef->nNodesRefactored, 1 );
    EXPECT_EQ( Vec_IntSize( pManRef->vMemory ), 0 );
    EXPECT_EQ( Abc_NtkNodeNum( pNtk ), 6 );

    Dec_GraphFree( pFForm );
    Vec_PtrFree( vLeaves );
    Abc_NtkManRefStop( pManRef );
    Abc_NtkDelete( pNtk );
}

/*!
  \brief Step 4 of refactoring: the truth table becomes a cover
  (Kit_TruthIsop).

  If the table is not constant, Abc_NodeRefactor asks Kit_TruthToGraph for a
  factored form (abcRefactor.c:188). The first half of that call is
  Kit_TruthIsop (kitIsop.c:134): it finds an irredundant sum of products
  (ISOP) and writes it into the manager's vMemory, one entry per cube. A
  cube is one int with two bits per variable: the bit pair of variable i
  holds 2 for a positive literal ("1"), 1 for a negative literal ("0") and
  0 for a variable the cube does not depend on ("-").

  The recursion (kitIsop.c:224) splits on the topmost variable of the
  support, solves the two cofactors and assembles their covers, prefixing
  each subcube with its variable's literal. Variables the cover does not
  need stay "-".

  The return value says which function the cover represents: 0 the table as
  handed over, 1 its complement. Kit_TruthToGraph passes it on as the fCompl
  argument of Kit_SopFactor (kitGraph.c:369), which complements the factored
  form at the end (kitFactor.c:85-86). With fTryBoth = 1, as
  abcRefactor.c:188 does, both polarities are solved and the smaller cover
  wins (fewer cubes, then fewer literals). The input array is restored
  either way: the two Kit_TruthNot around the complement solve cancel
  (kitIsop.c:164-175).

  The table must be valid for nVars: the onset has to lie within the 2^nVars
  rows. A set bit outside makes the support search run past the variables
  and the library aborts on an assert (kitIsop.c:380, seen while measuring).
*/
TEST(RefactorTest, TruthIsopWritesCoverOfGeneralTables) {
    Vec_Int_t * vCover = Vec_IntAlloc( 1 << 16 );   // as Abc_NtkManRefStart does (abcRefactor.c:260)
    unsigned Truth;
    int RetValue;

    // a & b: one cube over both variables, direct polarity
    Truth = 0x88888888;
    RetValue = Kit_TruthIsop( &Truth, 2, vCover, 1 );
    EXPECT_EQ( RetValue, 0 );
    ASSERT_EQ( Vec_IntSize( vCover ), 1 );
    EXPECT_EQ( Vec_IntEntry( vCover, 0 ), 0x0a );   // "11": a and b positive

    // a & !b: the negative literal is encoded as 1
    Truth = 0x22222222;
    RetValue = Kit_TruthIsop( &Truth, 2, vCover, 1 );
    EXPECT_EQ( RetValue, 0 );
    ASSERT_EQ( Vec_IntSize( vCover ), 1 );
    EXPECT_EQ( Vec_IntEntry( vCover, 0 ), 0x06 );   // "10": a positive, b negative

    // a | b with fTryBoth: the complement has one cube and wins, so the
    // polarity flag comes back 1 and the cover describes !a & !b
    Truth = 0xEEEEEEEE;
    RetValue = Kit_TruthIsop( &Truth, 2, vCover, 1 );
    EXPECT_EQ( RetValue, 1 );
    ASSERT_EQ( Vec_IntSize( vCover ), 1 );
    EXPECT_EQ( Vec_IntEntry( vCover, 0 ), 0x05 );   // "00"
    // the input array is restored: the two complementations cancel
    EXPECT_EQ( Truth, 0xEEEEEEEE );

    // a | b without fTryBoth: only the direct polarity is solved, two cubes
    Truth = 0xEEEEEEEE;
    RetValue = Kit_TruthIsop( &Truth, 2, vCover, 0 );
    EXPECT_EQ( RetValue, 0 );
    ASSERT_EQ( Vec_IntSize( vCover ), 2 );
    EXPECT_EQ( Vec_IntEntry( vCover, 0 ), 0x08 );   // "-1": b only
    EXPECT_EQ( Vec_IntEntry( vCover, 1 ), 0x02 );   // "1-": a only

    // a ^ b: both polarities need two cubes, the direct one is kept
    Truth = 0x66666666;
    RetValue = Kit_TruthIsop( &Truth, 2, vCover, 1 );
    EXPECT_EQ( RetValue, 0 );
    ASSERT_EQ( Vec_IntSize( vCover ), 2 );
    EXPECT_EQ( Vec_IntEntry( vCover, 0 ), 0x06 );   // "10"
    EXPECT_EQ( Vec_IntEntry( vCover, 1 ), 0x09 );   // "01"
    EXPECT_EQ( Truth, 0x66666666 );

    // a table refactor computes: the step-2 walk measured 0x6060606060606060
    // for the three-leaf window with cut [b, c, a]; its function a(b ^ c)
    // gives two cubes over a, b, c, direct polarity
    Truth = 0x60606060;
    RetValue = Kit_TruthIsop( &Truth, 3, vCover, 1 );
    EXPECT_EQ( RetValue, 0 );
    ASSERT_EQ( Vec_IntSize( vCover ), 2 );
    EXPECT_EQ( Vec_IntEntry( vCover, 0 ), 0x26 );   // "101": a & b & !c
    EXPECT_EQ( Vec_IntEntry( vCover, 1 ), 0x29 );   // "011": a & !b & c
    EXPECT_EQ( Truth, 0x60606060 );

    // majority: three cubes whichever polarity is tried
    Truth = 0xE8E8E8E8;
    RetValue = Kit_TruthIsop( &Truth, 3, vCover, 1 );
    EXPECT_EQ( RetValue, 0 );
    ASSERT_EQ( Vec_IntSize( vCover ), 3 );
    EXPECT_EQ( Vec_IntEntry( vCover, 0 ), 0x28 );   // "-11"
    EXPECT_EQ( Vec_IntEntry( vCover, 1 ), 0x22 );   // "1-1"
    EXPECT_EQ( Vec_IntEntry( vCover, 2 ), 0x0a );   // "11-"

    Vec_IntFree( vCover );
}

ABC_NAMESPACE_IMPL_END
