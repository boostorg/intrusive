/////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga  2026-2026.
//
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/intrusive for documentation.
//
/////////////////////////////////////////////////////////////////////////////

#include <boost/config.hpp>

#ifdef BOOST_NO_EXCEPTIONS

int main()
{
   return 0;
}

#else //BOOST_NO_EXCEPTIONS

//Tests that exceptions thrown by user functors propagate to the
//caller and leave the container in a valid state
//
//It also tests that noexcept functions don't call these functors.
//
//Each container family is tested with several options that select
//different code paths.

#include <boost/intrusive/set.hpp>
#include <boost/intrusive/avl_set.hpp>
#include <boost/intrusive/sg_set.hpp>
#include <boost/intrusive/splay_set.hpp>
#include <boost/intrusive/bs_set.hpp>
#include <boost/intrusive/treap_set.hpp>
#include <boost/intrusive/list.hpp>
#include <boost/intrusive/slist.hpp>
#include <boost/intrusive/unordered_set.hpp>
#include <boost/core/lightweight_test.hpp>
#include <cstddef>
#include <iterator>

namespace bi = boost::intrusive;

//Throw control
//
//The containers construct the functors (compare<>, priority<>, hash<>) or call the
//value operators (operator==, operator<), so the functors must use read global flags.
//When a flag is armed, the next functor that reads it throws and disarms the flag.
//
//There are two flags because unordered containers need hasher and equality functor.
//
// - g_pred_throw_active: comparators, priority, predicates, operator==/<
// - g_hash_throw_armed: hashers
//
//Functions taking `bool &armed` argument receive a reference to one of these two
//globals, never other state.
static bool g_pred_throw_active = false;
static bool g_hash_throw_armed = false;
//Number of calls that an armed functor ignores before it throws
static std::size_t g_throw_skip = 0;

struct test_exception {};

//Called by every throwing functor: `armed` is the global flag that the functor reads
static void maybe_throw(bool &armed)
{
   if(armed){
      if(g_throw_skip){
         --g_throw_skip;
         return;
      }
      armed = false;
      throw test_exception();
   }
}

//Hooks with options that select other code paths
struct os_tag;
struct au_tag;
struct mk_tag;
typedef bi::set_base_hook
   < bi::tag<os_tag>, bi::optimize_size<true> >                                  rb_os_hook;
typedef bi::avl_set_base_hook
   < bi::tag<os_tag>, bi::optimize_size<true> >                                  avl_os_hook;
typedef bi::list_base_hook
   < bi::tag<au_tag>, bi::link_mode<bi::auto_unlink> >                           au_list_hook;
typedef bi::slist_base_hook
   < bi::tag<au_tag>, bi::link_mode<bi::auto_unlink> >                           au_slist_hook;
typedef bi::unordered_set_base_hook
   < bi::tag<mk_tag>, bi::store_hash<true>, bi::optimize_multikey<true> >        mk_hook;

struct value
   : public bi::set_base_hook<>
   , public rb_os_hook
   , public bi::avl_set_base_hook<>
   , public avl_os_hook
   , public bi::bs_set_base_hook<>
   , public bi::list_base_hook<>
   , public au_list_hook
   , public bi::slist_base_hook<>
   , public au_slist_hook
   , public bi::unordered_set_base_hook<>
   , public mk_hook
{
   int v_;

   explicit value(int v = 0) : v_(v) {}

   friend bool operator==(const value &a, const value &b)
   {  maybe_throw(g_pred_throw_active); return a.v_ == b.v_;  }

   friend bool operator<(const value &a, const value &b)
   {  maybe_throw(g_pred_throw_active); return a.v_ < b.v_;  }
};

struct throwing_less
{
   bool operator()(const value &a, const value &b) const
   {  maybe_throw(g_pred_throw_active); return a.v_ < b.v_;  }
};

struct throwing_equal
{
   bool operator()(const value &a, const value &b) const
   {  maybe_throw(g_pred_throw_active); return a.v_ == b.v_;  }
};

struct throwing_is_4
{
   bool operator()(const value &a) const
   {  maybe_throw(g_pred_throw_active); return a.v_ == 4;  }
};

//Elements nearer to 4 have more priority, so that the top of the treap is 4
//and the treap of 1..7 is balanced: erasing the top needs a rotation.
struct throwing_priority
{
   static int distance(const value &a)
   {  return a.v_ < 4 ? 4 - a.v_ : a.v_ - 4;  }

   bool operator()(const value &a, const value &b) const
   {  maybe_throw(g_pred_throw_active); return distance(a) < distance(b);  }
};

struct throwing_hash
{
   std::size_t operator()(const value &a) const
   {  maybe_throw(g_hash_throw_armed); return std::size_t(a.v_);  }
};

template<bool B>
struct bool_tag {};

struct null_disposer
{  void operator()(value *) const {}  };

struct new_cloner
{  value *operator()(const value &v) const {  return new value(v);  }  };

struct delete_disposer
{  void operator()(value *p) const {  delete p;  }  };

static const std::size_t N = 7u;
static const std::size_t N2 = 3u;

//Initializes values to 1..N and values2 to N+1..N+N2
void init_values(value (&values)[N], value (&values2)[N2])
{
   for(std::size_t i = 0; i != N; ++i)
      values[i].v_ = int(i + 1u);
   for(std::size_t i = 0; i != N2; ++i)
      values2[i].v_ = int(N + i + 1u);
}

template<class Cont>
std::size_t iterated_size(Cont &c)
{  return std::size_t(std::distance(c.begin(), c.end()));  }

template<class Cont>
bool contains(Cont &c, const value &v)
{
   for(typename Cont::iterator it = c.begin(), itend = c.end(); it != itend; ++it){
      if(&*it == &v)
         return true;
   }
   return false;
}

//Test helpers
//
//Each tested member is wrapped in a functor object (`f`) so that the same helper can arm
//a flag, call the member, catch the exception and check the container state:
//
// - test_throws:       the member must throw and offer the strong guarantee
// - test_throws_basic: the member must throw and offer the basic guarantee
// - test_no_throw:     the member is noexcept, so it must not call any functor

//Strong guarantee
template<class Cont, class F>
void test_throws(Cont &c, F f, bool &armed)
{
   const std::size_t old_size = c.size();
   bool thrown = false;
   armed = true;
   try{
      f(c);
   }
   catch(test_exception &){
      thrown = true;
   }
   armed = false;
   BOOST_TEST(thrown);
   BOOST_TEST(c.size() == old_size);
   BOOST_TEST(iterated_size(c) == old_size);
}

//Basic guarantee
template<class Cont, class F>
void test_throws_basic
   (Cont &c, Cont &c2, F f, value (&values)[N], value (&values2)[N2])
{
   bool thrown = false;
   g_pred_throw_active = true;
   try{
      f(c, c2);
   }
   catch(test_exception &){
      thrown = true;
   }
   g_pred_throw_active = false;
   BOOST_TEST(thrown);
   BOOST_TEST(c.size()  == iterated_size(c));
   BOOST_TEST(c2.size() == iterated_size(c2));
   c.check();
   c2.check();
   std::size_t found = 0;
   value *const ranges[2][2] = { { &values[0],  &values[0] + N    }
                               , { &values2[0], &values2[0] + N2  } };
   for(std::size_t r = 0; r != 2; ++r){
      for(value *p = ranges[r][0]; p != ranges[r][1]; ++p){
         if(contains(c, *p) || contains(c2, *p)){
            ++found;
         }
         else{
            BOOST_TEST(Cont::node_algorithms::inited(Cont::value_traits::to_node_ptr(*p)));
         }
      }
   }
   BOOST_TEST(found == c.size() + c2.size());
}

template<class Cont, class F>
void test_no_throw(Cont &c, F f)
{
   bool thrown = false;
   g_pred_throw_active = g_hash_throw_armed = true;
   try{
      f(c);
   }
   catch(test_exception &){
      thrown = true;
   }
   g_pred_throw_active = g_hash_throw_armed = false;
   BOOST_TEST(!thrown);
}

//////////////////////////////////////////
//Functors shared by several containers
//////////////////////////////////////////

struct cont_insert
{
   value *v_;
   template<class Cont>
   void operator()(Cont &c) const
   {  c.insert(*v_);  }
};

struct cont_insert_range
{
   value *v_;
   template<class Cont>
   void operator()(Cont &c) const
   {  c.insert(v_, v_ + 1);  }
};

struct cont_insert_check
{
   template<class Cont>
   void operator()(Cont &c) const
   {
      typename Cont::insert_commit_data data;
      c.insert_check(value(4), data);
   }
};

struct cont_find
{
   template<class Cont>
   void operator()(Cont &c) const
   {  c.find(value(4));  }
};

struct cont_find_const
{
   template<class Cont>
   void operator()(const Cont &c) const
   {  c.find(value(4));  }
};

struct cont_count
{
   template<class Cont>
   void operator()(const Cont &c) const
   {  c.count(value(4));  }
};

struct cont_equal_range
{
   template<class Cont>
   void operator()(Cont &c) const
   {  c.equal_range(value(4));  }
};

struct cont_equal_range_const
{
   template<class Cont>
   void operator()(const Cont &c) const
   {  c.equal_range(value(4));  }
};

struct cont_erase_key
{
   template<class Cont>
   void operator()(Cont &c) const
   {  c.erase(value(4));  }
};

struct cont_erase_and_dispose_key
{
   template<class Cont>
   void operator()(Cont &c) const
   {  c.erase_and_dispose(value(4), null_disposer());  }
};

struct cont_equal
{
   template<class Cont>
   void operator()(const Cont &c) const
   {  (void)(c == c);  }
};

struct cont_less
{
   template<class Cont>
   void operator()(const Cont &c) const
   {  (void)(c < c);  }
};

struct cont_iterator_to
{
   template<class Cont>
   void operator()(Cont &c) const
   {  c.iterator_to(*c.begin());  }
};

struct cont_iterator_to_const
{
   template<class Cont>
   void operator()(const Cont &c) const
   {  c.iterator_to(*c.begin());  }
};

struct cont_erase_it
{
   template<class Cont>
   void operator()(Cont &c) const
   {  c.erase(c.cbegin());  }
};

struct cont_erase_range
{
   template<class Cont>
   void operator()(Cont &c) const
   {  c.erase(c.cbegin(), ++c.cbegin());  }
};

struct cont_erase_and_dispose_it
{
   template<class Cont>
   void operator()(Cont &c) const
   {  c.erase_and_dispose(c.cbegin(), null_disposer());  }
};

struct cont_erase_and_dispose_range
{
   template<class Cont>
   void operator()(Cont &c) const
   {  c.erase_and_dispose(c.cbegin(), ++c.cbegin(), null_disposer());  }
};

struct cont_merge
{
   template<class Cont>
   void operator()(Cont &c, Cont &c2) const
   {  c.merge(c2);  }
};

//insert_unique_commit is noexcept: the debug check of the insertion
//position calls the comparator and its exceptions must not escape
template<class Cont>
void test_insert_commit()
{
   //Insert between two elements, so that both neighbours are compared
   value v0(0), v2(2), v(1);
   Cont c;
   c.insert(v0);
   c.insert(v2);
   typename Cont::insert_commit_data data;
   BOOST_TEST(c.insert_check(v, data).second);
   g_pred_throw_active = true;
   bool thrown = false;
   try{
      c.insert_commit(v, data);
   }
   catch(test_exception &){
      thrown = true;
   }
   g_pred_throw_active = false;
   BOOST_TEST(!thrown);
   BOOST_TEST(c.size() == 3u);
   c.clear();
}

//////////////////////////////////////////
//Tree containers: insertion, search and erasure call the comparator
//(and the priority comparator in treaps), operator== and operator<
//call the value operators. merge calls the comparator.
//////////////////////////////////////////

struct tree_insert_hint
{
   value *v_;
   template<class Cont>
   void operator()(Cont &c) const
   {  c.insert(c.cbegin(), *v_);  }
};

struct tree_lower_bound
{
   template<class Cont>
   void operator()(Cont &c) const
   {  c.lower_bound(value(4));  }
};

struct tree_upper_bound
{
   template<class Cont>
   void operator()(const Cont &c) const
   {  c.upper_bound(value(4));  }
};

struct tree_bounded_range
{
   template<class Cont>
   void operator()(Cont &c) const
   {  c.bounded_range(value(2), value(5), true, true);  }
};

struct tree_push_back
{
   value *v_;
   template<class Cont>
   void operator()(Cont &c) const
   {  c.push_back(*v_);  }
};

struct tree_push_front
{
   value *v_;
   template<class Cont>
   void operator()(Cont &c) const
   {  c.push_front(*v_);  }
};

struct tree_insert_before
{
   value *v_;
   template<class Cont>
   void operator()(Cont &c) const
   {  c.insert_before(c.cbegin(), *v_);  }
};

//insert_check only exists in containers with unique keys
template<class Cont>
void test_tree_unique(Cont &, bool_tag<false>)
{}

template<class Cont>
void test_tree_unique(Cont &c, bool_tag<true>)
{
   test_throws(c, cont_insert_check(), g_pred_throw_active);
   test_insert_commit<Cont>();
}

//Treaps: insert_check also takes the priority
struct treap_insert_check
{
   template<class Cont>
   void operator()(Cont &c) const
   {
      typename Cont::insert_commit_data data;
      c.insert_check(value(4), value(4), data);
   }
};

template<class Cont>
void test_treap_unique(Cont &, bool_tag<false>)
{}

template<class Cont>
void test_treap_unique(Cont &c, bool_tag<true>)
{
   test_throws(c, treap_insert_check(), g_pred_throw_active);

   //insert_commit is noexcept
   value v0(0);
   typename Cont::insert_commit_data data;
   BOOST_TEST(c.insert_check(v0, v0, data).second);
   g_pred_throw_active = true;
   c.insert_commit(v0, data);
   g_pred_throw_active = false;
   BOOST_TEST(c.size() == N + 1u);
   c.erase(c.iterator_to(v0));
}

//Treaps: these functions call the priority comparator, see test_treap
template<class Cont>
void test_tree_no_throw(Cont &, value (&)[N], bool_tag<true>)
{}

template<class Cont>
void test_tree_no_throw(Cont &c, value (&values)[N], bool_tag<false>)
{
   test_no_throw(c, cont_iterator_to());
   test_no_throw(c, cont_iterator_to_const());

   value v_minus1(-1), v0(0), v8(8);
   {  tree_insert_before f = { &v0 };     test_no_throw(c, f);  }
   {  tree_push_front f = { &v_minus1 };  test_no_throw(c, f);  }
   {  tree_push_back f = { &v8 };         test_no_throw(c, f);  }
   BOOST_TEST(c.size() == N + 3u);
   //Erases -1, 0, 1 and 2
   test_no_throw(c, cont_erase_it());
   test_no_throw(c, cont_erase_range());
   test_no_throw(c, cont_erase_and_dispose_it());
   test_no_throw(c, cont_erase_and_dispose_range());
   BOOST_TEST(c.size() == N - 1u);
   BOOST_TEST(c.begin()->v_ == 3);
   c.check();
   c.clear();
   c.insert(&values[0], &values[0] + N);
}

template<class Cont, bool Unique, bool Treap>
void test_tree(value (&values)[N], value (&values2)[N2])
{
   Cont c(&values[0], &values[0] + N);

   value v(4);
   {  cont_insert f = { &v };        test_throws(c, f, g_pred_throw_active);  }
   {  tree_insert_hint f = { &v };   test_throws(c, f, g_pred_throw_active);  }
   {  cont_insert_range f = { &v };  test_throws(c, f, g_pred_throw_active);  }
   BOOST_TEST(!v.bi::set_base_hook<>::is_linked());
   BOOST_TEST(!v.rb_os_hook::is_linked());
   BOOST_TEST(!v.bi::avl_set_base_hook<>::is_linked());
   BOOST_TEST(!v.avl_os_hook::is_linked());
   BOOST_TEST(!v.bi::bs_set_base_hook<>::is_linked());
   test_throws(c, cont_find(), g_pred_throw_active);
   test_throws(c, cont_find_const(), g_pred_throw_active);
   test_throws(c, cont_count(), g_pred_throw_active);
   test_throws(c, tree_lower_bound(), g_pred_throw_active);
   test_throws(c, tree_upper_bound(), g_pred_throw_active);
   test_throws(c, cont_equal_range(), g_pred_throw_active);
   test_throws(c, cont_equal_range_const(), g_pred_throw_active);
   test_throws(c, tree_bounded_range(), g_pred_throw_active);
   test_throws(c, cont_erase_key(), g_pred_throw_active);
   test_throws(c, cont_erase_and_dispose_key(), g_pred_throw_active);
   test_throws(c, cont_equal(), g_pred_throw_active);
   test_throws(c, cont_less(), g_pred_throw_active);
   //Splay trees are restructured by the searches
   c.check();
   test_tree_unique(c, bool_tag<Unique && !Treap>());
   test_treap_unique(c, bool_tag<Unique && Treap>());
   test_tree_no_throw(c, values, bool_tag<Treap>());

   {
      Cont c2(&values2[0], &values2[0] + N2);
      test_throws_basic(c, c2, cont_merge(), values, values2);
      c2.clear();
   }
   c.clear();
}

//Treap: these functions only call the priority comparator

typedef bi::treap_multiset
   < value, bi::compare<throwing_less>, bi::priority<throwing_priority> > treap_t;

struct treap_erase_top
{
   void operator()(treap_t &c) const
   {  c.erase(c.top());  }
};

struct treap_erase_range
{
   void operator()(treap_t &c) const
   {  c.erase(c.top(), c.end());  }
};

struct treap_erase_and_dispose_top
{
   void operator()(treap_t &c) const
   {  c.erase_and_dispose(c.top(), null_disposer());  }
};

struct treap_erase_and_dispose_range
{
   void operator()(treap_t &c) const
   {  c.erase_and_dispose(c.top(), c.end(), null_disposer());  }
};

//The inserted values have the greatest priority, so they must be rotated
struct treap_insert_before
{
   value *v_;
   void operator()(treap_t &c) const
   {  c.insert_before(c.find(value(5)), *v_);  }
};

void test_treap(value (&values)[N])
{
   treap_t c(&values[0], &values[0] + N);
   BOOST_TEST(c.top()->v_ == 4);
   test_throws(c, treap_erase_top(), g_pred_throw_active);
   test_throws(c, treap_erase_range(), g_pred_throw_active);
   test_throws(c, treap_erase_and_dispose_top(), g_pred_throw_active);
   test_throws(c, treap_erase_and_dispose_range(), g_pred_throw_active);
   BOOST_TEST(c.top()->v_ == 4);

   //Inserted values, with the same priority as the top. The strong
   //guarantee leaves them unlinked if the priority comparator throws.
   value v(4);
   {  treap_insert_before f = { &v };  test_throws(c, f, g_pred_throw_active);  }
   {  tree_push_back f = { &v };       test_throws(c, f, g_pred_throw_active);  }
   {  tree_push_front f = { &v };      test_throws(c, f, g_pred_throw_active);  }
   BOOST_TEST(!v.bi::bs_set_base_hook<>::is_linked());
   c.check();
   c.clear();
}

//merge calls the comparator and the priority comparator (rotations of both treaps).
//If any of these calls throws, both treaps stay valid and each element is in one of them.
template<class Cont, class Cont2>
void test_treap_merge_dir(value (&values)[N], value (&values2)[N2], bool to_first)
{
   for(std::size_t skip = 0; ; ++skip){
      Cont c(&values[0], &values[0] + N);
      Cont2 c2(&values2[0], &values2[0] + N2);
      bool thrown = false;
      g_throw_skip = skip;
      g_pred_throw_active = true;
      try{
         if(to_first)
            c.merge(c2);
         else
            c2.merge(c);
      }
      catch(test_exception &){
         thrown = true;
      }
      g_pred_throw_active = false;
      g_throw_skip = 0;
      BOOST_TEST(c.size()  == iterated_size(c));
      BOOST_TEST(c2.size() == iterated_size(c2));
      BOOST_TEST(c.size() + c2.size() == N + N2);
      c.check();
      c2.check();
      std::size_t found = 0;
      for(std::size_t i = 0; i != N; ++i)
         found += std::size_t(contains(c, values[i]) || contains(c2, values[i]));
      for(std::size_t i = 0; i != N2; ++i)
         found += std::size_t(contains(c, values2[i]) || contains(c2, values2[i]));
      BOOST_TEST(found == N + N2);
      c.clear();
      c2.clear();
      if(!thrown)
         break;
   }
}

//The same order as throwing_less, but a different type: merge does a full search for each element
struct throwing_less_other : throwing_less {};

template<class Cont, class Cont2>
void test_treap_merge(value (&values)[N], value (&values2)[N2])
{
   //In order merge
   test_treap_merge_dir<Cont, Cont>(values, values2, true);
   test_treap_merge_dir<Cont, Cont>(values, values2, false);
   //Full search
   test_treap_merge_dir<Cont, Cont2>(values, values2, true);
   test_treap_merge_dir<Cont, Cont2>(values, values2, false);
}

//Priority with state: inverse_ inverts the order. The copy assignment can throw.
struct stateful_priority
{
   explicit stateful_priority(bool inverse = false) : inverse_(inverse) {}

   stateful_priority(const stateful_priority &o) : inverse_(o.inverse_) {}

   stateful_priority &operator=(const stateful_priority &o)
   {  maybe_throw(g_pred_throw_active); inverse_ = o.inverse_; return *this;  }

   bool operator()(const value &a, const value &b) const
   {
      const int da = throwing_priority::distance(a), db = throwing_priority::distance(b);
      return inverse_ ? db < da : da < db;
   }

   bool inverse_;
};

typedef bi::treap_multiset
   < value, bi::compare<throwing_less>, bi::priority<stateful_priority> > sp_treap_t;

//clone_from copies the priority before cloning the nodes: if the copy throws,
//the destination does not get nodes ordered by another priority
void treap_clone(sp_treap_t &dst, sp_treap_t &src, bool move_src)
{
   if(move_src)
      dst.clone_from(boost::move(src), new_cloner(), delete_disposer());
   else
      dst.clone_from(static_cast<const sp_treap_t&>(src), new_cloner(), delete_disposer());
}

void test_treap_clone_from(value (&values)[N], bool move_src)
{
   sp_treap_t src(&values[0], &values[0] + N);
   sp_treap_t dst(throwing_less(), stateful_priority(true));
   g_pred_throw_active = true;
   try{
      treap_clone(dst, src, move_src);
      BOOST_TEST(false);
   }
   catch(test_exception &){
   }
   g_pred_throw_active = false;
   BOOST_TEST(dst.empty());
   BOOST_TEST(dst.priority_comp().inverse_);
   //Without exceptions, the destination gets the priority of the source
   treap_clone(dst, src, move_src);
   BOOST_TEST(!dst.priority_comp().inverse_);
   BOOST_TEST(dst.size() == N);
   BOOST_TEST(dst.top()->v_ == 4);
   dst.check();
   dst.clear_and_dispose(delete_disposer());
   src.clear();
}

//////////////////////////////////////////
//list/slist: remove, unique, sort and merge call operator==, operator<
//or the passed predicate.
//////////////////////////////////////////

struct list_remove
{
   template<class Cont>
   void operator()(Cont &c) const
   {  c.remove(value(4));  }
};

struct list_remove_and_dispose
{
   template<class Cont>
   void operator()(Cont &c) const
   {  c.remove_and_dispose(value(4), null_disposer());  }
};

struct list_remove_if
{
   template<class Cont>
   void operator()(Cont &c) const
   {  c.remove_if(throwing_is_4());  }
};

struct list_remove_and_dispose_if
{
   template<class Cont>
   void operator()(Cont &c) const
   {  c.remove_and_dispose_if(throwing_is_4(), null_disposer());  }
};

struct list_unique
{
   template<class Cont>
   void operator()(Cont &c) const
   {  c.unique();  }
};

struct list_unique_pred
{
   template<class Cont>
   void operator()(Cont &c) const
   {  c.unique(throwing_equal());  }
};

struct list_unique_and_dispose
{
   template<class Cont>
   void operator()(Cont &c) const
   {  c.unique_and_dispose(null_disposer());  }
};

struct list_unique_and_dispose_pred
{
   template<class Cont>
   void operator()(Cont &c) const
   {  c.unique_and_dispose(throwing_equal(), null_disposer());  }
};

struct list_sort
{
   template<class Cont>
   void operator()(Cont &c, Cont &) const
   {  c.sort();  }
};

struct list_sort_pred
{
   template<class Cont>
   void operator()(Cont &c, Cont &) const
   {  c.sort(throwing_less());  }
};

struct list_merge_pred
{
   template<class Cont>
   void operator()(Cont &c, Cont &c2) const
   {  c.merge(c2, throwing_less());  }
};

//Throws test_exception. The call is not a throw expression, so a noexcept
//function that calls it does not cause a warning.
void throw_test_exception()
{  throw test_exception();  }

//The operation of minimal_iterator that is not noexcept
enum minimal_iterator_op
{  op_none, op_compare, op_compare_nonconst, op_compare_to_bool
,  op_increment, op_deref, op_deref_to_ref };

//Iterator over an array of values with only the operations that the range functions
//can use: copy construction, destruction, "!=", prefix "++" and "*".
//The operation Op is not noexcept. If Op is op_compare, op_increment or op_deref, the
//operation also throws when the iterator points to throw_at (the left operand of "!=").
//These are the three positions in the loop of the range functions where an exception
//can occur. The other operations throw at the same positions, so they are only used
//in the noexcept checks.
template<minimal_iterator_op Op>
class minimal_iterator
{
   public:
   struct bool_proxy
   {
      operator bool() const BOOST_NOEXCEPT_IF(Op != op_compare_to_bool)
      {  return b_;  }
      bool b_;
   };

   struct ref_proxy
   {
      operator value &() const BOOST_NOEXCEPT_IF(Op != op_deref_to_ref)
      {  return *p_;  }
      value *p_;
   };

   explicit minimal_iterator(value *p, const value *throw_at = 0) BOOST_NOEXCEPT
      : p_(p), throw_at_(throw_at)
   {}

   minimal_iterator(const minimal_iterator &other) BOOST_NOEXCEPT
      : p_(other.p_), throw_at_(other.throw_at_)
   {}

   ref_proxy operator*() const BOOST_NOEXCEPT_IF(Op != op_deref)
   {
      if(Op == op_deref && p_ == throw_at_)
         throw_test_exception();
      ref_proxy r = { p_ };
      return r;
   }

   minimal_iterator &operator++() BOOST_NOEXCEPT_IF(Op != op_increment)
   {
      if(Op == op_increment && p_ == throw_at_)
         throw_test_exception();
      ++p_;
      return *this;
   }

   //The range functions compare non-const lvalues, so this overload is selected
   friend bool_proxy operator!=(minimal_iterator &a, minimal_iterator &b)
      BOOST_NOEXCEPT_IF(Op != op_compare && Op != op_compare_nonconst)
   {
      if(Op == op_compare && a.p_ == a.throw_at_)
         throw_test_exception();
      bool_proxy r = { a.p_ != b.p_ };
      return r;
   }

   friend bool_proxy operator!=(const minimal_iterator &a, const minimal_iterator &b)
      BOOST_NOEXCEPT_IF(Op != op_compare)
   {
      if(Op == op_compare && a.p_ == a.throw_at_)
         throw_test_exception();
      bool_proxy r = { a.p_ != b.p_ };
      return r;
   }

   private:
   //Range functions do not assign iterators
   minimal_iterator &operator=(const minimal_iterator &);

   value *p_;
   const value *throw_at_;
};

#if !defined(BOOST_NO_CXX11_NOEXCEPT)

//Compile-time check of the noexcept specification of the range functions
template<class Cont, minimal_iterator_op Op>
void test_sequence_range_noexcept_op()
{
   using boost::move_detail::declval;
   typedef typename Cont::const_iterator const_iterator;
   typedef minimal_iterator<Op> it_t;
   const bool nothrow = Op == op_none;
   BOOST_INTRUSIVE_STATIC_ASSERT(( noexcept(declval<Cont&>().insert(declval<const_iterator>(), declval<const it_t&>(), declval<const it_t&>())) == nothrow ));
   BOOST_INTRUSIVE_STATIC_ASSERT(( noexcept(declval<Cont&>().assign(declval<const it_t&>(), declval<const it_t&>())) == nothrow ));
   BOOST_INTRUSIVE_STATIC_ASSERT(( noexcept(Cont(declval<const it_t&>(), declval<const it_t&>())) == nothrow ));
   //dispose_and_assign must not be noexcept if an operation of the iterator can throw
   BOOST_INTRUSIVE_STATIC_ASSERT(( nothrow || !noexcept(declval<Cont&>().dispose_and_assign
                                      (null_disposer(), declval<const it_t&>(), declval<const it_t&>())) ));
}

#endif   //#if !defined(BOOST_NO_CXX11_NOEXCEPT)


template<class Cont>
void test_sequence_range_noexcept()
{
   #if !defined(BOOST_NO_CXX11_NOEXCEPT)
   //The range functions are noexcept only if the operations of the iterator are
   test_sequence_range_noexcept_op<Cont, op_none>();
   test_sequence_range_noexcept_op<Cont, op_compare>();
   test_sequence_range_noexcept_op<Cont, op_compare_nonconst>();
   test_sequence_range_noexcept_op<Cont, op_compare_to_bool>();
   test_sequence_range_noexcept_op<Cont, op_increment>();
   test_sequence_range_noexcept_op<Cont, op_deref>();
   test_sequence_range_noexcept_op<Cont, op_deref_to_ref>();

   //Check that the range functions are noexcept for raw pointers
   using boost::move_detail::declval;
   typedef typename Cont::const_iterator const_iterator;
   BOOST_INTRUSIVE_STATIC_ASSERT(( noexcept(declval<Cont&>().insert(declval<const_iterator>(), declval<value*>(), declval<value*>())) ));
   BOOST_INTRUSIVE_STATIC_ASSERT(( noexcept(declval<Cont&>().assign(declval<value*>(), declval<value*>())) ));
   BOOST_INTRUSIVE_STATIC_ASSERT(( noexcept(Cont(declval<value*>(), declval<value*>())) ));
   #endif
}

//The operation Op of the iterator throws at values2[1]. Basic guarantee: the elements
//linked before the exception stay in the container.
template<class Cont, minimal_iterator_op Op>
void test_sequence_range_throw(value (&values)[N], value (&values2)[N2])
{
   typedef minimal_iterator<Op> throwing_iterator;
   const throwing_iterator b(&values2[0], &values2[1]), e(&values2[0] + N2, &values2[1]);
   //When an exception happens, values2[0] remains and, if "++"
   //throws, also values2[1], because "++" is called after the link.
   const std::size_t linked = Op == op_increment ? 2u : 1u;
   //Insertion at the beginning and at the end (the cached last node of slist changes)
   for(std::size_t i = 0; i != 2; ++i){
      Cont c(&values[0], &values[0] + N);
      bool thrown = false;
      try{
         c.insert(i ? c.cend() : c.cbegin(), b, e);
      }
      catch(test_exception &){
         thrown = true;
      }
      BOOST_TEST(thrown);
      BOOST_TEST(c.size() == N + linked);
      BOOST_TEST(iterated_size(c) == N + linked);
      BOOST_TEST(contains(c, values2[0]));
      BOOST_TEST(contains(c, values2[1]) == (linked == 2u));
      BOOST_TEST(!contains(c, values2[2]));
      c.check();
      c.clear();
   }
   {
      Cont c(&values[0], &values[0] + N);
      bool thrown = false;
      try{
         c.assign(b, e);
      }
      catch(test_exception &){
         thrown = true;
      }
      BOOST_TEST(thrown);
      BOOST_TEST(c.size() == linked);
      BOOST_TEST(iterated_size(c) == linked);
      BOOST_TEST(contains(c, values2[0]));
      BOOST_TEST(contains(c, values2[1]) == (linked == 2u));
      c.check();
      c.clear();
   }
   {
      Cont c(&values[0], &values[0] + N);
      bool thrown = false;
      try{
         c.dispose_and_assign(null_disposer(), b, e);
      }
      catch(test_exception &){
         thrown = true;
      }
      BOOST_TEST(thrown);
      BOOST_TEST(c.size() == linked);
      BOOST_TEST(iterated_size(c) == linked);
      BOOST_TEST(contains(c, values2[0]));
      BOOST_TEST(contains(c, values2[1]) == (linked == 2u));
      c.check();
      c.clear();
   }
   {
      //The destructor of the base class unlinks the elements inserted by the constructor
      bool thrown = false;
      try{
         Cont c(b, e);
      }
      catch(test_exception &){
         thrown = true;
      }
      BOOST_TEST(thrown);
      BOOST_TEST(Cont::node_algorithms::inited(Cont::value_traits::to_node_ptr(values2[0])));
      BOOST_TEST(Cont::node_algorithms::inited(Cont::value_traits::to_node_ptr(values2[1])));
   }
}

template<class Cont>
void test_sequence_range(value (&values)[N], value (&values2)[N2])
{
   test_sequence_range_noexcept<Cont>();
   //The range functions compile with an iterator that has only the needed operations
   {
      const minimal_iterator<op_none> b(&values[0]), e(&values[0] + N);
      Cont c(b, e);
      BOOST_TEST(c.size() == N);
      c.assign(b, e);
      BOOST_TEST(c.size() == N);
      c.clear();
      c.insert(c.cend(), b, e);
      BOOST_TEST(c.size() == N);
      c.clear();
   }
   test_sequence_range_throw<Cont, op_compare>(values, values2);
   test_sequence_range_throw<Cont, op_deref>(values, values2);
   test_sequence_range_throw<Cont, op_increment>(values, values2);
}

template<class Cont>
void test_sequence(value (&values)[N], value (&values2)[N2])
{
   test_sequence_range<Cont>(values, values2);
   Cont c(&values[0], &values[0] + N);
   test_throws(c, list_remove(), g_pred_throw_active);
   test_throws(c, list_remove_and_dispose(), g_pred_throw_active);
   test_throws(c, list_remove_if(), g_pred_throw_active);
   test_throws(c, list_remove_and_dispose_if(), g_pred_throw_active);
   test_throws(c, list_unique(), g_pred_throw_active);
   test_throws(c, list_unique_pred(), g_pred_throw_active);
   test_throws(c, list_unique_and_dispose(), g_pred_throw_active);
   test_throws(c, list_unique_and_dispose_pred(), g_pred_throw_active);
   test_throws(c, cont_equal(), g_pred_throw_active);
   test_throws(c, cont_less(), g_pred_throw_active);
   c.check();

   //Basic guarantee
   {
      Cont c2(&values2[0], &values2[0] + N2);
      test_throws_basic(c, c2, cont_merge(), values, values2);
      //A throwing merge can move some or all elements from c2 to c
      //so rebuild both containers to obtain the original state
      c.clear();
      c2.clear();
      c.insert(c.end(), &values[0], &values[0] + N);
      c2.insert(c2.end(), &values2[0], &values2[0] + N2);
      test_throws_basic(c, c2, list_merge_pred(), values, values2);
      c2.clear();
   }
   c.clear();
   {
      //Reverse order, so that sort must move the elements
      Cont c2;
      c.insert(c.end(), &values[0], &values[0] + N);
      c.reverse();
      test_throws_basic(c, c2, list_sort(), values, values2);
      c.clear();
      c.insert(c.end(), &values[0], &values[0] + N);
      c.reverse();
      test_throws_basic(c, c2, list_sort_pred(), values, values2);
   }
   c.clear();
}

//////////////////////////////////////////
//Unordered containers: insertion, search and erasure call the hasher and the equality
//functor (operator==). The rehash functions and clone_from call the hasher unless
//the hash is stored. The noexcept functions must not call them.
//////////////////////////////////////////

struct uset_bucket
{
   template<class Cont>
   void operator()(const Cont &c) const
   {  c.bucket(value(4));  }
};

struct uset_local_iterator_to
{
   template<class Cont>
   void operator()(Cont &c) const
   {  c.local_iterator_to(*c.begin());  }
};

struct uset_local_iterator_to_const
{
   template<class Cont>
   void operator()(const Cont &c) const
   {  c.local_iterator_to(*c.begin());  }
};

struct uset_incremental_rehash
{
   template<class Cont>
   void operator()(Cont &c) const
   {  c.incremental_rehash(true);  }
};

//Checks that the container is empty, but usable, after a failed rehash
template<class Cont>
void test_empty_after_throw(Cont &c, value (&values)[N])
{
   BOOST_TEST(c.empty());
   BOOST_TEST(c.begin() == c.end());
   c.insert(&values[0], &values[0] + N);
   BOOST_TEST(c.size() == N);
   BOOST_TEST(iterated_size(c) == N);
}

//insert_check only exists in containers with unique keys
template<class Cont>
void test_unordered_unique(Cont &, bool_tag<false>)
{}

template<class Cont>
void test_unordered_unique(Cont &c, bool_tag<true>)
{
   test_throws(c, cont_insert_check(), g_hash_throw_armed);
   test_throws(c, cont_insert_check(), g_pred_throw_active);

   //insert_commit and insert_fast_commit are noexcept
   value v(8);
   typename Cont::insert_commit_data data;
   BOOST_TEST(c.insert_check(v, data).second);
   g_pred_throw_active = g_hash_throw_armed = true;
   c.insert_commit(v, data);
   g_pred_throw_active = g_hash_throw_armed = false;
   BOOST_TEST(c.size() == N + 1u);
   c.erase(c.iterator_to(v));

   BOOST_TEST(c.insert_check(v, data).second);
   g_pred_throw_active = g_hash_throw_armed = true;
   c.insert_fast_commit(v, data);
   g_pred_throw_active = g_hash_throw_armed = false;
   BOOST_TEST(c.size() == N + 1u);
   c.erase(c.iterator_to(v));
}

//iterator_to calls the hasher with linear buckets if the hash is not stored
template<class Cont>
void test_unordered_iterator_to(Cont &c, bool_tag<false>)
{
   test_no_throw(c, cont_iterator_to());
   test_no_throw(c, cont_iterator_to_const());
}

template<class Cont>
void test_unordered_iterator_to(Cont &c, bool_tag<true>)
{
   test_throws(c, cont_iterator_to(), g_hash_throw_armed);
   test_throws(c, cont_iterator_to_const(), g_hash_throw_armed);
}

//Only incremental containers have incremental_rehash
template<class Cont>
void test_unordered_incremental(Cont &, bool_tag<false>)
{}

template<class Cont>
void test_unordered_incremental(Cont &c, bool_tag<true>)
{
   //The initial split count is half the bucket count, so the container can grow
   const std::size_t split = c.split_count();
   BOOST_TEST(split < c.bucket_count());
   BOOST_IF_CONSTEXPR(!Cont::store_hash){
      //Strong guarantee. The split moves the elements with keys 4 and 12 from bucket 0
      //to bucket 4 and keeps the elements with key 8. The hasher throws after "skip"
      //calls, so some elements are already in the new bucket: equal elements must
      //stay adjacent, so count() finds all of them.
      value extra[] = { value(8), value(12), value(4), value(8), value(12) };
      const std::size_t extra_n = Cont::unique_keys ? 2u : sizeof(extra)/sizeof(extra[0]);
      c.insert(&extra[0], &extra[0] + extra_n);
      const std::size_t count4  = c.count(value(4));
      const std::size_t count8  = c.count(value(8));
      const std::size_t count12 = c.count(value(12));
      //The split calls the hasher once for each element of bucket 0: value(4) and the extra ones
      for(std::size_t skip = 0; skip != extra_n + 1u; ++skip){
         g_throw_skip = skip;
         test_throws(c, uset_incremental_rehash(), g_hash_throw_armed);
         BOOST_TEST(c.split_count() == split);
         BOOST_TEST(c.count(value(4))  == count4);
         BOOST_TEST(c.count(value(8))  == count8);
         BOOST_TEST(c.count(value(12)) == count12);
      }
      for(std::size_t i = 0; i != extra_n; ++i)
         c.erase(c.iterator_to(extra[i]));
   }
   BOOST_TEST(c.incremental_rehash(true));
   BOOST_TEST(c.split_count() == split + 1u);
   //Shrinking does not call the hasher
   g_hash_throw_armed = true;
   BOOST_TEST(c.incremental_rehash(false));
   BOOST_TEST(g_hash_throw_armed);
   g_hash_throw_armed = false;
   BOOST_TEST(c.split_count() == split);
}

template<class Cont>
void test_unordered(value (&values)[N], std::size_t bucket_count1, std::size_t bucket_count2)
{
   typedef typename Cont::bucket_type   bucket_t;
   typedef typename Cont::bucket_traits bucket_traits_t;
   //Linear buckets need one more bucket for the sentinel
   const std::size_t overhead = Cont::linear_buckets ? 1u : 0u;
   bucket_t buckets1[32], buckets2[32], buckets3[32];

   Cont c(&values[0], &values[0] + N, bucket_traits_t(buckets1, bucket_count1 + overhead));

   //Functions that call the hasher and the equality functor. Each one is tested twice:
   //first the hasher throws, then the hasher works and the equality functor throws.
   value v(4);
   bool *const flags[] = { &g_hash_throw_armed, &g_pred_throw_active };
   for(std::size_t i = 0; i != sizeof(flags)/sizeof(flags[0]); ++i){
      bool &armed = *flags[i];
      {  cont_insert f = { &v };        test_throws(c, f, armed);  }
      {  cont_insert_range f = { &v };  test_throws(c, f, armed);  }
      test_throws(c, cont_find(), armed);
      test_throws(c, cont_find_const(), armed);
      test_throws(c, cont_count(), armed);
      test_throws(c, cont_equal_range(), armed);
      test_throws(c, cont_equal_range_const(), armed);
      test_throws(c, cont_equal(), armed);
      test_throws(c, cont_erase_key(), armed);
      test_throws(c, cont_erase_and_dispose_key(), armed);
   }
   BOOST_TEST(!v.bi::unordered_set_base_hook<>::is_linked());
   BOOST_TEST(!v.mk_hook::is_linked());
   test_throws(c, uset_bucket(), g_hash_throw_armed);
   test_unordered_unique(c, bool_tag<Cont::unique_keys>());
   test_unordered_iterator_to(c, bool_tag<Cont::linear_buckets && !Cont::store_hash>());

   //noexcept functions
   test_no_throw(c, uset_local_iterator_to());
   test_no_throw(c, uset_local_iterator_to_const());
   test_no_throw(c, cont_erase_it());
   test_no_throw(c, cont_erase_range());
   test_no_throw(c, cont_erase_and_dispose_it());
   test_no_throw(c, cont_erase_and_dispose_range());
   BOOST_TEST(c.size() == N - 4u);
   c.clear();
   c.insert(&values[0], &values[0] + N);

   test_unordered_incremental(c, bool_tag<Cont::incremental>());

   //clone_from with a different bucket count does not copy the structure: it calls the
   //hasher if the hash is not stored. The cloned elements are disposed on exception.
   BOOST_IF_CONSTEXPR(!Cont::store_hash){
      Cont c2(bucket_traits_t(buckets3, bucket_count2 + overhead));
      bool thrown = false;
      g_hash_throw_armed = true;
      try{
         c2.clone_from(c, new_cloner(), delete_disposer());
      }
      catch(test_exception &){
         thrown = true;
      }
      g_hash_throw_armed = false;
      BOOST_TEST(thrown);
      BOOST_TEST(c2.empty());
      BOOST_TEST(c2.begin() == c2.end());
      BOOST_TEST(c.size() == N);
   }

   //rehash calls the hasher if the hash is not stored, full_rehash always calls it.
   //Basic guarantee: the elements are unlinked and the container is left empty.
   {
      bool thrown = false;
      g_hash_throw_armed = true;
      try{
         c.rehash(bucket_traits_t(buckets2, bucket_count2 + overhead));
      }
      catch(test_exception &){
         thrown = true;
      }
      g_hash_throw_armed = false;
      BOOST_TEST(thrown == !Cont::store_hash);
      if(thrown)
         test_empty_after_throw(c, values);
      BOOST_TEST(c.size() == N);
   }
   {
      bool thrown = false;
      g_hash_throw_armed = true;
      try{
         c.full_rehash();
      }
      catch(test_exception &){
         thrown = true;
      }
      g_hash_throw_armed = false;
      BOOST_TEST(thrown);
      test_empty_after_throw(c, values);
   }
   c.clear();
}

//Rehash of linear buckets: other bucket array sizes and the same bucket array

typedef bi::unordered_multiset
   < value, bi::hash<throwing_hash>, bi::linear_buckets<true> > linear_uset_t;
typedef linear_uset_t::bucket_type   linear_bucket_t;
typedef linear_uset_t::bucket_traits linear_bucket_traits_t;

//new_bucket_count == 0 means full_rehash. The rehash fails and leaves the container empty:
//it must still be usable (linear buckets need the sentinel bucket to stop the iteration).
void test_linear_rehash
   ( value (&values)[N], linear_bucket_t *old_buckets, std::size_t old_bucket_count
   , linear_bucket_t *new_buckets, std::size_t new_bucket_count)
{
   linear_uset_t c( &values[0], &values[0] + N
                  , linear_bucket_traits_t(old_buckets, old_bucket_count));
   BOOST_TEST(c.size() == N);
   bool thrown = false;
   g_hash_throw_armed = true;
   try{
      if(new_bucket_count)
         c.rehash(linear_bucket_traits_t(new_buckets, new_bucket_count));
      else
         c.full_rehash();
   }
   catch(test_exception &){
      thrown = true;
   }
   g_hash_throw_armed = false;
   BOOST_TEST(thrown);
   for(std::size_t i = 0; i != N; ++i)
      BOOST_TEST(!values[i].bi::unordered_set_base_hook<>::is_linked());
   test_empty_after_throw(c, values);
   c.clear();
}

void test_linear_rehash(value (&values)[N])
{
   //Linear buckets need one more bucket for the sentinel
   linear_bucket_t buckets1[16], buckets2[16];
   //Different bucket arrays, bigger and smaller
   test_linear_rehash(values, buckets1, 6, buckets2, 12);
   test_linear_rehash(values, buckets1, 12, buckets2, 6);
   //Same bucket array: bigger (the old sentinel is a bucket of the new array) and smaller
   test_linear_rehash(values, buckets1, 6, buckets1, 12);
   test_linear_rehash(values, buckets1, 12, buckets1, 6);
   //full_rehash
   test_linear_rehash(values, buckets1, 6, 0, 0);
}

//////////////////////////////////////////
//Tested variants
//////////////////////////////////////////

void test_trees(value (&values)[N], value (&values2)[N2])
{
   typedef bi::compare<throwing_less> cmp;
   typedef bi::base_hook<bi::bs_set_base_hook<> > bs_hook;

   //Red-black: compressed node colors, linear time size
   test_tree< bi::set<value, cmp>, true, false >(values, values2);
   test_tree< bi::multiset<value, cmp, bi::constant_time_size<false> >, false, false >(values, values2);
   test_tree< bi::set<value, cmp, bi::base_hook<rb_os_hook> >, true, false >(values, values2);
   //AVL: compressed balance
   test_tree< bi::avl_set<value, cmp>, true, false >(values, values2);
   test_tree< bi::avl_multiset<value, cmp, bi::base_hook<avl_os_hook> >, false, false >(values, values2);
   //Scapegoat: float and integer alpha
   test_tree< bi::sg_set<value, cmp, bs_hook>, true, false >(values, values2);
   test_tree< bi::sg_multiset<value, cmp, bs_hook, bi::floating_point<false> >, false, false >(values, values2);
   //Splay: searches restructure the tree
   test_tree< bi::splay_set<value, cmp, bs_hook>, true, false >(values, values2);
   test_tree< bi::splay_multiset<value, cmp, bs_hook, bi::constant_time_size<false> >, false, false >(values, values2);
   //Unbalanced
   test_tree< bi::bs_set<value, cmp>, true, false >(values, values2);
   test_tree< bi::bs_multiset<value, cmp>, false, false >(values, values2);
   //Treap: priority comparator
   test_tree< bi::treap_set<value, cmp, bi::priority<throwing_priority> >, true, true >(values, values2);
   test_tree< treap_t, false, true >(values, values2);
   test_treap(values);
   typedef bi::compare<throwing_less_other> cmp_other;
   test_treap_merge< bi::treap_set<value, cmp, bi::priority<throwing_priority> >
                   , bi::treap_set<value, cmp_other, bi::priority<throwing_priority> > >(values, values2);
   test_treap_merge< treap_t
                   , bi::treap_multiset<value, cmp_other, bi::priority<throwing_priority> > >(values, values2);
   test_treap_clone_from(values, false);
   test_treap_clone_from(values, true);
}

void test_sequences(value (&values)[N], value (&values2)[N2])
{
   test_sequence< bi::list<value> >(values, values2);
   test_sequence< bi::list<value, bi::constant_time_size<false> > >(values, values2);
   test_sequence< bi::list<value, bi::base_hook<au_list_hook>, bi::constant_time_size<false> > >(values, values2);
   test_sequence< bi::slist<value> >(values, values2);
   test_sequence< bi::slist<value, bi::constant_time_size<false> > >(values, values2);
   test_sequence< bi::slist<value, bi::linear<true> > >(values, values2);
   test_sequence< bi::slist<value, bi::cache_last<true> > >(values, values2);
   test_sequence< bi::slist<value, bi::linear<true>, bi::cache_last<true> > >(values, values2);
   test_sequence< bi::slist<value, bi::base_hook<au_slist_hook>, bi::constant_time_size<false> > >(values, values2);
}

void test_unordereds(value (&values)[N])
{
   typedef bi::hash<throwing_hash> hash;
   typedef bi::unordered_set<value, hash> uset_t;
   typedef bi::unordered_multiset<value, hash> umset_t;
   typedef bi::unordered_multiset
      < value, hash, bi::power_2_buckets<true>, bi::constant_time_size<false> > p2_umset_t;
   typedef bi::unordered_set
      < value, hash, bi::linear_buckets<true>, bi::cache_begin<true> > cache_linear_uset_t;
   typedef bi::unordered_set
      < value, hash, bi::incremental<true> > incremental_uset_t;
   typedef bi::unordered_multiset
      < value, hash, bi::incremental<true> > incremental_umset_t;
   typedef bi::unordered_set
      < value, hash, bi::fastmod_buckets<true> > fastmod_uset_t;
   //Stored hash and multikey optimization
   typedef bi::unordered_multiset
      < value, bi::base_hook<mk_hook>, hash, bi::compare_hash<true>
      , bi::cache_begin<true> > mk_umset_t;
   typedef bi::unordered_multiset
      < value, bi::base_hook<mk_hook>, hash, bi::linear_buckets<true> > mk_linear_umset_t;

   test_unordered<uset_t>(values, 8, 16);
   test_unordered<umset_t>(values, 8, 16);
   test_unordered<p2_umset_t>(values, 8, 16);
   test_unordered<cache_linear_uset_t>(values, 8, 16);
   test_unordered<incremental_uset_t>(values, 8, 16);
   test_unordered<incremental_umset_t>(values, 8, 16);
   test_unordered<fastmod_uset_t>(values
      , fastmod_uset_t::suggested_upper_bucket_count(8), fastmod_uset_t::suggested_upper_bucket_count(16));
   test_unordered<mk_umset_t>(values, 8, 16);
   test_unordered<mk_linear_umset_t>(values, 8, 16);
   test_linear_rehash(values);
}

int main()
{
   value values[N];
   value values2[N2];
   init_values(values, values2);

   test_trees(values, values2);
   test_sequences(values, values2);
   test_unordereds(values);

   return boost::report_errors();
}

#endif //BOOST_NO_EXCEPTIONS
