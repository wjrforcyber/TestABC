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

ABC_NAMESPACE_IMPL_END
