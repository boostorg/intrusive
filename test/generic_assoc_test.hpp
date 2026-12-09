/////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Olaf Krzikalla 2004-2006.
// (C) Copyright Ion Gaztanaga  2006-2021.
// (C) Copyright Daniel Steck   2021
//
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/intrusive for documentation.
//
/////////////////////////////////////////////////////////////////////////////
#include <boost/container/vector.hpp> //vector
#include <algorithm> //std::next_permutation
#include <cstddef>   //std::size_t
#include <boost/intrusive/detail/config_begin.hpp>
#include "common_functors.hpp"
#include <boost/intrusive/options.hpp>
#include <boost/intrusive/detail/mpl.hpp>
#include <boost/intrusive/detail/iterator.hpp>
#include <boost/core/lightweight_test.hpp>
#include <boost/move/detail/meta_utils.hpp>   //declval
#include "test_macros.hpp"
#include "test_container.hpp"

namespace boost{
namespace intrusive{
namespace test{

BOOST_INTRUSIVE_HAS_MEMBER_FUNC_CALLED(has_splay_up, splay_up)

BOOST_INTRUSIVE_HAS_MEMBER_FUNC_CALLED(has_splay_down, splay_down)

BOOST_INTRUSIVE_HAS_MEMBER_FUNC_CALLED(has_rebalance, rebalance)

BOOST_INTRUSIVE_HAS_MEMBER_FUNC_CALLED(has_insert_before, insert_before)

BOOST_INTRUSIVE_HAS_MEMBER_FUNC_CALLED(is_treap, priority_comp)

//rebalance is private in red-black, AVL and treap trees, but has_rebalance
//also detects private members
template<class Assoc>
struct is_rebalanceable
{
   typedef typename Assoc::node_algorithms   node_algorithms;
   typedef typename Assoc::node_traits       node_traits;
   static const bool value = has_rebalance<Assoc>::value
      && !detail::is_same<node_algorithms, rbtree_algorithms<node_traits> >::value
      && !detail::is_same<node_algorithms, avltree_algorithms<node_traits> >::value
      && !is_treap<Assoc>::value;
};

template<class ContainerDefiner>
struct test_generic_assoc
{
   typedef typename ContainerDefiner::value_cont_type    value_cont_type;

   static void test_all(value_cont_type&);
   static void test_root(value_cont_type&);
   static void test_clone(value_cont_type&);
   static void test_moved_from(value_cont_type&);
   static void test_move_constructor_predicates(value_cont_type&);
   static void test_insert_erase_burst();
   static void test_swap_nodes();
   static void test_transfer_from(value_cont_type&);
   template <class Assoc>
      static void test_perfect_binary_tree_of_height_2(value_cont_type &values, Assoc &assoc);
   static void test_container_from_end(value_cont_type&, detail::true_type);
   static void test_container_from_end(value_cont_type&, detail::false_type) {}
   static void test_splay_up(value_cont_type&, detail::true_type);
   static void test_splay_up(value_cont_type&, detail::false_type) {}
   static void test_splay_down(value_cont_type&, detail::true_type);
   static void test_splay_down(value_cont_type&, detail::false_type) {}
   static void test_rebalance(value_cont_type&, detail::true_type);
   static void test_rebalance(value_cont_type&, detail::false_type) {}
   static void test_insert_before(value_cont_type&, detail::true_type);
   static void test_insert_before(value_cont_type&, detail::false_type) {}
   static void test_container_from_iterator(value_cont_type&, detail::true_type);
   static void test_container_from_iterator(value_cont_type&, detail::false_type) {}
};

template<class ContainerDefiner>
void test_generic_assoc<ContainerDefiner>::
   test_container_from_iterator(value_cont_type& values, detail::true_type)
{
   typedef typename ContainerDefiner::template container
      <>::type assoc_type;
   assoc_type testset(values.begin(), values.end());
   typedef typename assoc_type::iterator        it_type;
   typedef typename assoc_type::const_iterator  cit_type;
   typedef typename assoc_type::size_type       sz_type;
   sz_type sz = testset.size();
   for(it_type b(testset.begin()), e(testset.end()); b != e; ++b)
   {
      assoc_type &s = assoc_type::container_from_iterator(b);
      const assoc_type &cs = assoc_type::container_from_iterator(cit_type(b));
      BOOST_TEST(&s == &cs);
      BOOST_TEST(&s == &testset);
      s.erase(b);
      BOOST_TEST(testset.size() == (sz-1));
      s.insert(*b);
      BOOST_TEST(testset.size() == sz);
   }
}

template<class ContainerDefiner>
void test_generic_assoc<ContainerDefiner>::test_insert_erase_burst()
{
   //value_cont_type values;
   const std::size_t MaxValues = 200;
   value_cont_type values(MaxValues);
   for(std::size_t i = 0; i != MaxValues; ++i){
      (&values[i])->value_ = (int)i;
   }

   typedef typename ContainerDefiner::template container
      <>::type  assoc_type;
   typedef typename assoc_type::iterator iterator;

   {  //Ordered insertion + erasure
      assoc_type testset (values.begin(), values.end());
      TEST_INTRUSIVE_SEQUENCE_EXPECTED(testset, testset.begin());
      testset.check();
      iterator it(testset.begin()), itend(testset.end());
      for(std::size_t i = 0; it != itend; ++i){
         BOOST_TEST(&*it == &values[i]);
         it = testset.erase(it);
         testset.check();
      }
      BOOST_TEST(testset.empty());
   }

   {  //Now random insertions + erasure
      assoc_type testset;
      typedef typename value_cont_type::iterator vec_iterator;
      boost::container::vector<vec_iterator> it_vector;
      //Random insertion
      for(vec_iterator it(values.begin()), itend(values.end())
         ; it != itend
         ; ++it){
         it_vector.push_back(it);
      }
      for(std::size_t i = 0; i != MaxValues; ++i){
         testset.insert(*it_vector[i]);
         testset.check();
      }
      TEST_INTRUSIVE_SEQUENCE_EXPECTED(testset, testset.begin());
      //Random erasure
      random_shuffle(it_vector.begin(), it_vector.end());
      for(std::size_t i = 0; i != MaxValues; ++i){
         testset.erase(testset.iterator_to(*it_vector[i]));
         testset.check();
      }
      BOOST_TEST(testset.empty());
   }
}

// Perfect binary tree of height 2
//            3                  |
//          /   \                |
//         1     5               |
//        / \   / \              |
//       0   2 4   6             |
template<class ContainerDefiner>
template <class Assoc>
void test_generic_assoc<ContainerDefiner>::test_perfect_binary_tree_of_height_2
   (value_cont_type &values, Assoc &assoc)
{
   //value_cont_type values;
   const std::size_t MaxValues = 7;
   BOOST_TEST(values.size() == MaxValues);
   for(std::size_t i = 0; i != MaxValues; ++i){
      (&values[i])->value_ = (int)i;
   }

   typedef typename Assoc::iterator iterator;

   BOOST_TEST( assoc.empty() );
   assoc.clear();

   const iterator it3 = assoc.insert_before(assoc.end(), values[3]);
   const iterator it1 = assoc.insert_before(it3, values[1]);
   const iterator it5 = assoc.insert_before(assoc.end(), values[5]);
   assoc.insert_before(it1, values[0]);
   assoc.insert_before(it3, values[2]);
   assoc.insert_before(it5, values[4]);
   assoc.insert_before(assoc.end(), values[6]);
}


template<class ContainerDefiner>
void test_generic_assoc<ContainerDefiner>::test_swap_nodes()
{
// Perfect binary tree of height 2
//            3                  |
//          /   \                |
//         1     5               |
//        / \   / \              |
//       0   2 4   6             |

   typedef typename ContainerDefiner::template container
      <>::type  assoc_type;
   typedef typename assoc_type::value_traits value_traits_t;
   typedef typename assoc_type::node_algorithms node_algorithms_t;
   const std::size_t MaxValues = 7;

   {  //Unrelated swap
      value_cont_type values(MaxValues);
      assoc_type testset;
      test_perfect_binary_tree_of_height_2(values, testset);

      node_algorithms_t::swap_nodes
         ( value_traits_t::to_node_ptr(values[0])
         , value_traits_t::to_node_ptr(values[4])
         );

      BOOST_TEST( (&*iterator_next(testset.begin(), 0) == &values[4]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 1) == &values[1]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 2) == &values[2]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 3) == &values[3]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 4) == &values[0]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 5) == &values[5]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 6) == &values[6]) );

      node_algorithms_t::swap_nodes
         ( value_traits_t::to_node_ptr(values[4])
         , value_traits_t::to_node_ptr(values[0])
         );

      BOOST_TEST( (&*iterator_next(testset.begin(), 0) == &values[0]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 1) == &values[1]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 2) == &values[2]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 3) == &values[3]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 4) == &values[4]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 5) == &values[5]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 6) == &values[6]) );
      
      testset.check();
   }

   {  //sibling leaf nodes
      value_cont_type values(MaxValues);
      assoc_type testset;
      test_perfect_binary_tree_of_height_2(values, testset);

      node_algorithms_t::swap_nodes
         ( value_traits_t::to_node_ptr(values[0])
         , value_traits_t::to_node_ptr(values[2])
         );

      BOOST_TEST( (&*iterator_next(testset.begin(), 0) == &values[2]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 1) == &values[1]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 2) == &values[0]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 3) == &values[3]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 4) == &values[4]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 5) == &values[5]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 6) == &values[6]) );

      node_algorithms_t::swap_nodes
         ( value_traits_t::to_node_ptr(values[0])
         , value_traits_t::to_node_ptr(values[2])
         );

      BOOST_TEST( (&*iterator_next(testset.begin(), 0) == &values[0]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 1) == &values[1]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 2) == &values[2]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 3) == &values[3]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 4) == &values[4]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 5) == &values[5]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 6) == &values[6]) );
      
      testset.check();
   }

   {  //sibling nodes
      value_cont_type values(MaxValues);
      assoc_type testset;
      test_perfect_binary_tree_of_height_2(values, testset);

      node_algorithms_t::swap_nodes
         ( value_traits_t::to_node_ptr(values[1])
         , value_traits_t::to_node_ptr(values[5])
         );

      BOOST_TEST( (&*iterator_next(testset.begin(), 0) == &values[0]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 1) == &values[5]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 2) == &values[2]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 3) == &values[3]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 4) == &values[4]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 5) == &values[1]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 6) == &values[6]) );

      node_algorithms_t::swap_nodes
         ( value_traits_t::to_node_ptr(values[1])
         , value_traits_t::to_node_ptr(values[5])
         );

      BOOST_TEST( (&*iterator_next(testset.begin(), 0) == &values[0]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 1) == &values[1]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 2) == &values[2]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 3) == &values[3]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 4) == &values[4]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 5) == &values[5]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 6) == &values[6]) );
      
      testset.check();
   }

   {  //left child
      value_cont_type values(MaxValues);
      assoc_type testset;
      test_perfect_binary_tree_of_height_2(values, testset);

      node_algorithms_t::swap_nodes
         ( value_traits_t::to_node_ptr(values[0])
         , value_traits_t::to_node_ptr(values[1])
         );

      BOOST_TEST( (&*iterator_next(testset.begin(), 0) == &values[1]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 1) == &values[0]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 2) == &values[2]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 3) == &values[3]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 4) == &values[4]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 5) == &values[5]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 6) == &values[6]) );

      node_algorithms_t::swap_nodes
         ( value_traits_t::to_node_ptr(values[0])
         , value_traits_t::to_node_ptr(values[1])
         );

      BOOST_TEST( (&*iterator_next(testset.begin(), 0) == &values[0]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 1) == &values[1]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 2) == &values[2]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 3) == &values[3]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 4) == &values[4]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 5) == &values[5]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 6) == &values[6]) );
      
      testset.check();
   }

   {  //right child
      value_cont_type values(MaxValues);
      assoc_type testset;
      test_perfect_binary_tree_of_height_2(values, testset);

      node_algorithms_t::swap_nodes
         ( value_traits_t::to_node_ptr(values[1])
         , value_traits_t::to_node_ptr(values[2])
         );

      BOOST_TEST( (&*iterator_next(testset.begin(), 0) == &values[0]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 1) == &values[2]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 2) == &values[1]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 3) == &values[3]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 4) == &values[4]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 5) == &values[5]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 6) == &values[6]) );

      node_algorithms_t::swap_nodes
         ( value_traits_t::to_node_ptr(values[1])
         , value_traits_t::to_node_ptr(values[2])
         );

      BOOST_TEST( (&*iterator_next(testset.begin(), 0) == &values[0]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 1) == &values[1]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 2) == &values[2]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 3) == &values[3]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 4) == &values[4]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 5) == &values[5]) );
      BOOST_TEST( (&*iterator_next(testset.begin(), 6) == &values[6]) );
      
      testset.check();
   }
}

template<class ContainerDefiner>
void test_generic_assoc<ContainerDefiner>::test_all(value_cont_type& values)
{
   typedef typename ContainerDefiner::template container
      <>::type assoc_type;
   test_root(values);
   test_clone(values);
   test_moved_from(values);
   test_transfer_from(values);
   test_move_constructor_predicates(values);
   test_container_from_end(values, detail::bool_< assoc_type::has_container_from_iterator >());
   test_splay_up(values, detail::bool_< has_splay_up< assoc_type >::value >());
   test_splay_down(values, detail::bool_< has_splay_down< assoc_type >::value >());
   test_rebalance(values, detail::bool_< is_rebalanceable< assoc_type >::value >());
   test_insert_before(values, detail::bool_< has_insert_before< assoc_type >::value >());
   test_insert_erase_burst();
   test_swap_nodes();
   test_container_from_iterator(values, detail::bool_< assoc_type::has_container_from_iterator >());
}

//transfer_from takes the nodes of the source: the elements keep their addresses,
//the source is left empty and both containers stay usable
template<class ContainerDefiner>
void test_generic_assoc<ContainerDefiner>::test_transfer_from(value_cont_type& values)
{
   typedef typename ContainerDefiner::template container
      <>::type assoc_type;
   assoc_type src(values.begin(), values.end());
   const std::size_t n = src.size();
   typename assoc_type::iterator const first = src.begin();
   assoc_type dst;
   dst.transfer_from(src);
   BOOST_TEST(src.empty());
   BOOST_TEST(dst.size() == n);
   BOOST_TEST(dst.begin() == first);
   //An empty source
   assoc_type empty;
   empty.transfer_from(src);
   BOOST_TEST(empty.empty() && src.empty());
   //Both containers stay usable
   dst.erase(dst.begin());
   BOOST_TEST(dst.size() == n - 1u);
   src.transfer_from(dst);
   BOOST_TEST(dst.empty() && src.size() == n - 1u);
   src.clear();
}

template<class ContainerDefiner>
void test_generic_assoc<ContainerDefiner>::test_root(value_cont_type& values)
{
   typedef typename ContainerDefiner::template container<>::type  assoc_type;
   typedef typename assoc_type::iterator                          iterator;
   typedef typename assoc_type::const_iterator                    const_iterator;

   assoc_type testset1;
   const assoc_type &ctestset1 = testset1;;

   BOOST_TEST( testset1.root()  ==  testset1.end());
   BOOST_TEST(ctestset1.root()  == ctestset1.cend());
   BOOST_TEST( testset1.croot() == ctestset1.cend());


   testset1.insert(values.begin(), values.end());

   iterator i = testset1.root();
   iterator i2(i);
   BOOST_TEST( i.go_parent().go_parent() == i2);

   const_iterator ci = ctestset1.root();
   const_iterator ci2(ci);
   BOOST_TEST( ci.go_parent().go_parent() == ci2);

   ci = testset1.croot();
   ci2 = ci;
   BOOST_TEST( ci.go_parent().go_parent() == ci2);
}

//Node cloner for node algorithms: it must not be called when the source is empty
template<class NodePtr>
struct unused_node_cloner
{
   NodePtr operator()(const NodePtr &) const
   {  BOOST_TEST(false); return NodePtr();  }
};

//Node disposer for node algorithms: unlinks the node (the values are not
//allocated) and counts the calls
template<class NodeAlgorithms>
struct counting_node_disposer
{
   std::size_t *count_;

   void operator()(const typename NodeAlgorithms::node_ptr &n) const
   {  NodeAlgorithms::init(n); ++*count_;  }
};

template<class ContainerDefiner>
void test_generic_assoc<ContainerDefiner>::test_clone(value_cont_type& values)
{
   {
      typedef typename ContainerDefiner::template container
         <>::type assoc_type;
      typedef typename assoc_type::value_type value_type;
      typedef typename assoc_type::size_type size_type;

      assoc_type testset1 (values.begin(), values.end());
      assoc_type testset2;


      size_type const testset1_oldsize = testset1.size();
      //clone_from itself has no effects
      testset1.clone_from(testset1, test::new_cloner<value_type>(), test::delete_disposer<value_type>());
      testset1.clone_from(boost::move(testset1), test::new_nonconst_cloner<value_type>(), test::delete_disposer<value_type>());
      BOOST_TEST (testset1.size() == testset1_oldsize);
      for(typename value_cont_type::iterator it = values.begin(); it != values.end(); ++it){
         BOOST_TEST (testset1.find(typename assoc_type::key_of_value()(*it)) != testset1.end());
      }

      testset2.clone_from(testset1, test::new_cloner<value_type>(), test::delete_disposer<value_type>());
      BOOST_TEST (testset1.size() == testset1_oldsize);
      BOOST_TEST (testset2 == testset1);
      testset2.clear_and_dispose(test::delete_noexcept_disposer<value_type>());
      BOOST_TEST (testset2.empty());

      //Now test move clone
      testset2.clone_from(boost::move(testset1), test::new_nonconst_cloner<value_type>(), test::delete_disposer<value_type>());
      BOOST_TEST (testset2 == testset1);
      testset2.clear_and_dispose(test::delete_noexcept_disposer<value_type>());
      BOOST_TEST (testset2.empty());

      //Empty source
      assoc_type empty_set;
      testset2.clone_from(empty_set, test::new_cloner<value_type>(), test::delete_disposer<value_type>());
      BOOST_TEST (testset2.empty());
      testset2.clone_from(testset1, test::new_cloner<value_type>(), test::delete_disposer<value_type>());
      testset2.clone_from(empty_set, test::new_cloner<value_type>(), test::delete_disposer<value_type>());
      BOOST_TEST (testset2.empty());
      testset2.clone_from(boost::move(empty_set), test::new_nonconst_cloner<value_type>(), test::delete_disposer<value_type>());
      BOOST_TEST (testset2.empty());
   }
   {  //The predicate is copied from the source, also if the source is empty
      typedef typename ContainerDefiner::template container
         <>::type default_type;
      typedef typename default_type::key_type key_type;
      typedef typename ContainerDefiner::template container
         < compare< tagged_less<key_type> > >::type assoc_type;
      typedef typename assoc_type::value_type value_type;

      assoc_type src(values.begin(), values.end(), tagged_less<key_type>(7));
      assoc_type empty_src((tagged_less<key_type>(8)));
      assoc_type dst((tagged_less<key_type>(3)));

      dst.clone_from(src, test::new_cloner<value_type>(), test::delete_disposer<value_type>());
      BOOST_TEST(dst.key_comp().tag_ == 7);
      BOOST_TEST(dst == src);
      dst.clear_and_dispose(test::delete_noexcept_disposer<value_type>());

      dst.clone_from(empty_src, test::new_cloner<value_type>(), test::delete_disposer<value_type>());
      BOOST_TEST(dst.empty());
      BOOST_TEST(dst.key_comp().tag_ == 8);

      assoc_type dst2((tagged_less<key_type>(3)));
      dst2.clone_from(boost::move(empty_src), test::new_nonconst_cloner<value_type>(), test::delete_disposer<value_type>());
      BOOST_TEST(dst2.empty());
      BOOST_TEST(dst2.key_comp().tag_ == 8);
      src.clear();
   }
   {  //Empty source with the node algorithms: the containers don't call
      //them with an empty source, so call them directly
      typedef typename ContainerDefiner::template container
         <>::type assoc_type;
      typedef typename assoc_type::node_algorithms node_algorithms;
      typedef typename assoc_type::node_ptr node_ptr;

      assoc_type empty_set, testset;
      const node_ptr empty_header = empty_set.end().pointed_node();
      const node_ptr header = testset.end().pointed_node();
      std::size_t disposed = 0;
      counting_node_disposer<node_algorithms> disposer = { &disposed };

      //Empty target: the header must stay empty
      node_algorithms::clone(empty_header, header, unused_node_cloner<node_ptr>(), disposer);
      BOOST_TEST (testset.begin() == testset.end());
      BOOST_TEST (node_algorithms::unique(header));
      BOOST_TEST (disposed == 0u);
      testset.insert(values.begin(), values.end());
      testset.check();
      //Sets don't insert the values with duplicated keys
      const std::size_t inserted = testset.size();
      BOOST_TEST (inserted != 0u);

      //Non-empty target: the nodes are disposed and the header must be empty
      node_algorithms::clone(empty_header, header, unused_node_cloner<node_ptr>(), disposer);
      BOOST_TEST (disposed == inserted);
      BOOST_TEST (node_algorithms::unique(header));
      BOOST_TEST (node_algorithms::begin_node(header) == node_algorithms::end_node(header));
      //Reset the size of the container, the nodes were erased by the algorithm
      testset.clear();
      BOOST_TEST (testset.begin() == testset.end());
      testset.insert(values.begin(), values.end());
      testset.check();
      BOOST_TEST (testset.size() == inserted);
      testset.clear();
   }
   {  //In non-balanced trees the shape
      //depends on the insertion order, so test all insertion orders
      typedef typename ContainerDefiner::template container
         <>::type assoc_type;
      typedef typename assoc_type::value_type value_type;

      const std::size_t NumValues = 5;
      value_cont_type vals(NumValues);
      std::size_t order[NumValues];
      for(std::size_t i = 0; i != NumValues; ++i){
         (&vals[i])->value_ = (int)i;
         order[i] = i;
      }

      do{
         assoc_type testset1;
         for(std::size_t i = 0; i != NumValues; ++i){
            testset1.insert(vals[order[i]]);
         }
         assoc_type testset2;
         testset2.clone_from(testset1, test::new_cloner<value_type>(), test::delete_disposer<value_type>());
         BOOST_TEST (testset2 == testset1);
         BOOST_TEST (testset2.size() == NumValues);
         BOOST_TEST (*testset2.begin()  == *testset1.begin());
         BOOST_TEST (*testset2.rbegin() == *testset1.rbegin());
         testset2.check();
         testset2.clear_and_dispose(test::delete_noexcept_disposer<value_type>());
         testset1.clear();
      }while(std::next_permutation(order, order + NumValues));
   }
}

//test: the moved-from container is empty and can be used again
template<class ContainerDefiner>
void test_generic_assoc<ContainerDefiner>::test_moved_from(value_cont_type& values)
{
   typedef typename ContainerDefiner::template container
      <>::type assoc_type;
   typedef typename assoc_type::value_type value_type;
   typedef typename assoc_type::size_type  size_type;

   assoc_type src (values.begin(), values.end());
   const size_type size = src.size();
   assoc_type dst (boost::move(src));
   BOOST_TEST (dst.size() == size);
   dst.check();

   //Observers, iteration and clear
   BOOST_TEST (src.empty());
   BOOST_TEST (src.size() == 0u);
   BOOST_TEST (src.begin() == src.end());
   BOOST_TEST (src.root() == src.end());
   src.check();
   src.clear();
   BOOST_TEST (src.empty());

   //clone_from to and from a moved-from container
   src.clone_from(dst, test::new_cloner<value_type>(), test::delete_disposer<value_type>());
   BOOST_TEST (src == dst);
   src.check();
   {
      assoc_type moved_from (boost::move(src));
      BOOST_TEST (src.empty());
      moved_from.clone_from(src, test::new_cloner<value_type>(), test::delete_disposer<value_type>());
      BOOST_TEST (moved_from.empty());
   }

   //swap
   src.swap(dst);
   BOOST_TEST (src.size() == size);
   BOOST_TEST (dst.empty());
   src.swap(dst);
   BOOST_TEST (dst.size() == size);

   //Insertions in a moved-from container
   dst.clear();
   src.insert(values.begin(), values.end());
   BOOST_TEST (src.size() == size);
   src.check();

   //Move assignment to a moved-from container
   assoc_type moved (boost::move(src));
   BOOST_TEST (src.empty());
   src = boost::move(moved);
   BOOST_TEST (src.size() == size);
   BOOST_TEST (moved.empty());
   src.check();
   src.clear();
}

template<class ContainerDefiner>
void test_generic_assoc<ContainerDefiner>::test_move_constructor_predicates(value_cont_type& values)
{
   typedef typename ContainerDefiner::template container
      <>::type default_type;
   typedef typename default_type::key_type key_type;
   typedef tracking_less<key_type> less_type;
   typedef typename ContainerDefiner::template container
      < compare<less_type> >::type assoc_type;
   typedef typename assoc_type::size_type size_type;

   assoc_type src(values.begin(), values.end(), less_type(7));
   const size_type size = src.size();
   predicate_counters::reset();
   assoc_type dst(boost::move(src));
   BOOST_TEST(predicate_counters::moves == 0);
   BOOST_TEST(predicate_counters::swaps == 0);
   BOOST_TEST(src.key_comp().tag_ == 7);
   BOOST_TEST(dst.key_comp().tag_ == 7);
   //The nodes moved, the moved-from container can still be used
   BOOST_TEST(src.empty());
   BOOST_TEST(dst.size() == size);
   dst.check();
   //Move assignment: the destination gets the comparison object and the nodes,
   //the source keeps its comparison object and is left empty
   assoc_type assigned((less_type(3)));
   predicate_counters::reset();
   assigned = boost::move(dst);
   BOOST_TEST(predicate_counters::moves == 0);
   BOOST_TEST(predicate_counters::swaps == 0);
   BOOST_TEST(assigned.key_comp().tag_ == 7);
   BOOST_TEST(dst.key_comp().tag_ == 7);
   BOOST_TEST(dst.empty());
   BOOST_TEST(assigned.size() == size);
   assigned.check();
   assigned.clear();
   src.insert(values.begin(), values.end());
   BOOST_TEST(src.size() == size);
   src.check();
   src.clear();
   {
      //With std::swap visible, swap(a, b) still calls the member swap, which
      //swaps the comparison objects: std::swap would copy them
      assoc_type a(values.begin(), values.end(), less_type(1));
      assoc_type b((less_type(2)));
      predicate_counters::reset();
      using std::swap;
      swap(a, b);
      BOOST_TEST(predicate_counters::copies == 0);
      BOOST_TEST(a.empty());
      BOOST_TEST(b.size() == size);
      BOOST_TEST(a.key_comp().tag_ == 2);
      BOOST_TEST(b.key_comp().tag_ == 1);
      b.check();
      b.clear();
   }

   #if !defined(BOOST_NO_CXX11_NOEXCEPT)
   using boost::move_detail::declval;
   //The default constructor and the constructor from the comparison object are
   //noexcept if the default and copy constructors of the comparison object are
   BOOST_INTRUSIVE_STATIC_ASSERT(( !noexcept(assoc_type()) ));
   BOOST_INTRUSIVE_STATIC_ASSERT((  noexcept(default_type()) ));
   BOOST_INTRUSIVE_STATIC_ASSERT(( !noexcept(assoc_type(declval<const typename assoc_type::key_compare&>())) ));
   BOOST_INTRUSIVE_STATIC_ASSERT((  noexcept(default_type(declval<const typename default_type::key_compare&>())) ));
   BOOST_INTRUSIVE_STATIC_ASSERT(( !noexcept(assoc_type(declval<assoc_type>())) ));
   BOOST_INTRUSIVE_STATIC_ASSERT((  noexcept(default_type(declval<default_type>())) ));
   BOOST_INTRUSIVE_STATIC_ASSERT(( !noexcept(declval<assoc_type&>() = declval<assoc_type>()) ));
   BOOST_INTRUSIVE_STATIC_ASSERT((  noexcept(declval<default_type&>() = declval<default_type>()) ));
   //key_comp() and value_comp() return copies
   BOOST_INTRUSIVE_STATIC_ASSERT(( !noexcept(declval<const assoc_type&>().key_comp()) ));
   BOOST_INTRUSIVE_STATIC_ASSERT(( !noexcept(declval<const assoc_type&>().value_comp()) ));
   BOOST_INTRUSIVE_STATIC_ASSERT((  noexcept(declval<const default_type&>().key_comp()) ));
   BOOST_INTRUSIVE_STATIC_ASSERT((  noexcept(declval<const default_type&>().value_comp()) ));
   //swap is noexcept if the swap of the comparison object is (the member and the
   //swap found by argument dependent lookup)
   typedef typename ContainerDefiner::template container
      < compare< swap_not_noexcept_less<key_type> > >::type swap_type;
   using boost::move_detail::is_nothrow_swappable;
   BOOST_INTRUSIVE_STATIC_ASSERT((  noexcept(declval<default_type&>().swap(declval<default_type&>())) ));
   BOOST_INTRUSIVE_STATIC_ASSERT((  is_nothrow_swappable<default_type>::value ));
   //Without expression SFINAE, is_nothrow_swappable can not find the swap of the
   //comparison object (found by argument dependent lookup)
   #if defined(BOOST_MOVE_TT_CXX11_IS_NOTHROW_SWAPPABLE)
   BOOST_INTRUSIVE_STATIC_ASSERT(( !noexcept(declval<swap_type&>().swap(declval<swap_type&>())) ));
   BOOST_INTRUSIVE_STATIC_ASSERT(( !is_nothrow_swappable<swap_type>::value ));
   #endif
   #endif
}

template<class ContainerDefiner>
void test_generic_assoc<ContainerDefiner>
   ::test_container_from_end(value_cont_type& values, detail::true_type)
{
   typedef typename ContainerDefiner::template container
      <>::type assoc_type;
   assoc_type testset (values.begin(), values.end());
   BOOST_TEST (testset == assoc_type::container_from_end_iterator(testset.end()));
   BOOST_TEST (testset == assoc_type::container_from_end_iterator(testset.cend()));
}

template<class ContainerDefiner>
void test_generic_assoc<ContainerDefiner>::test_splay_up
(value_cont_type& values, detail::true_type)
{
   typedef typename ContainerDefiner::template container
      <>::type assoc_type;

   typedef typename assoc_type::iterator iterator;
   typedef value_cont_type orig_set_t;
   std::size_t num_values;
   orig_set_t original_testset;
   {
      assoc_type testset (values.begin(), values.end());
      num_values = testset.size();
      original_testset = value_cont_type(testset.begin(), testset.end());
   }

   for(std::size_t i = 0; i != num_values; ++i){
      assoc_type testset (values.begin(), values.end());
      {
         iterator it = testset.begin();
         for(std::size_t j = 0; j != i; ++j, ++it){}
         testset.splay_up(it);
      }
      BOOST_TEST (testset.size() == num_values);
      iterator it = testset.begin();
      for( typename orig_set_t::const_iterator origit    = original_testset.begin()
         , origitend = original_testset.end()
         ; origit != origitend
         ; ++origit, ++it){
         BOOST_TEST(*origit == *it);
      }
   }
}

template<class ContainerDefiner>
void test_generic_assoc<ContainerDefiner>::test_splay_down
(value_cont_type& values, detail::true_type)
{
   typedef typename ContainerDefiner::template container
      <>::type assoc_type;

   typedef typename assoc_type::iterator iterator;
   typedef value_cont_type orig_set_t;
   std::size_t num_values;
   orig_set_t original_testset;
   {
      assoc_type testset (values.begin(), values.end());
      num_values = testset.size();
      original_testset = value_cont_type(testset.begin(), testset.end());
   }

   for(std::size_t i = 0; i != num_values; ++i){
      assoc_type testset (values.begin(), values.end());
      BOOST_TEST(testset.size() == num_values);
      {
         iterator it = testset.begin();
         for(std::size_t j = 0; j != i; ++j, ++it){}
         BOOST_TEST(*it == *testset.splay_down(typename assoc_type::key_of_value()(*it)));
         //Heterogeneous splay_down with an int key
         BOOST_TEST(*it == *testset.splay_down(key_int_of_int<assoc_type>((&*it)->int_value()), any_less()));
      }
      BOOST_TEST (testset.size() == num_values);
      iterator it = testset.begin();
      for( typename orig_set_t::const_iterator origit    = original_testset.begin()
         , origitend = original_testset.end()
         ; origit != origitend
         ; ++origit, ++it){
         BOOST_TEST(*origit == *it);
      }
   }
}

template<class ContainerDefiner>
void test_generic_assoc<ContainerDefiner>::test_rebalance
(value_cont_type& values, detail::true_type)
{
   typedef typename ContainerDefiner::template container
      <>::type assoc_type;
   typedef value_cont_type orig_set_t;
   orig_set_t original_testset;
   {
      assoc_type testset (values.begin(), values.end());
      original_testset.assign(testset.begin(), testset.end());
   }
   {
      assoc_type testset(values.begin(), values.end());
      testset.rebalance();
      TEST_INTRUSIVE_SEQUENCE_EXPECTED(original_testset, testset.begin());
   }

   {
      std::size_t numdata;
      {
         assoc_type testset(values.begin(), values.end());
         numdata = testset.size();
      }

      for(int i = 0; i != (int)numdata; ++i){
         assoc_type testset(values.begin(), values.end());
         typename assoc_type::iterator it = testset.begin();
         for(int j = 0; j  != i; ++j)  ++it;
         testset.rebalance_subtree(it);
         TEST_INTRUSIVE_SEQUENCE_EXPECTED(original_testset, testset.begin());
      }
   }
}

template<class ContainerDefiner>
void test_generic_assoc<ContainerDefiner>::test_insert_before
(value_cont_type& values, detail::true_type)
{
   typedef typename ContainerDefiner::template container
      <>::type assoc_type;
   {
      assoc_type testset;
      typedef typename value_cont_type::iterator vec_iterator;
      for(vec_iterator it(values.begin()), itend(values.end())
         ; it != itend
         ; ++it){
         testset.push_back(*it);
      }
      BOOST_TEST(testset.size() == values.size());
      TEST_INTRUSIVE_SEQUENCE_EXPECTED(values, testset.begin());
   }
   {
      assoc_type testset;
      typedef typename value_cont_type::iterator vec_iterator;

      for(vec_iterator it(--values.end()); true; --it){
         testset.push_front(*it);
       if(it == values.begin()){
            break;
       }
      }
      BOOST_TEST(testset.size() == values.size());
      TEST_INTRUSIVE_SEQUENCE_EXPECTED(values, testset.begin());
   }
   {
      assoc_type testset;
      typedef typename value_cont_type::iterator vec_iterator;
      typename assoc_type::iterator it_pos =
         testset.insert_before(testset.end(), *values.rbegin());
      testset.insert_before(testset.begin(), *values.begin());
      for(vec_iterator it(++values.begin()), itend(--values.end())
         ; it != itend
         ; ++it){
         testset.insert_before(it_pos, *it);
      }
      BOOST_TEST(testset.size() == values.size());
      TEST_INTRUSIVE_SEQUENCE_EXPECTED(values, testset.begin());
   }
}

}}}   //namespace boost::intrusive::test

#include <boost/intrusive/detail/config_end.hpp>
