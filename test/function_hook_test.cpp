/////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2010-2013
//
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/intrusive for documentation.
//
/////////////////////////////////////////////////////////////////////////////
#include <boost/intrusive/parent_from_member.hpp>
#include <boost/intrusive/list.hpp>
#include <boost/intrusive/slist.hpp>
#include <boost/intrusive/set.hpp>
#include <boost/intrusive/unordered_set.hpp>
#include <boost/intrusive/pointer_traits.hpp>
#include <boost/move/detail/to_raw_pointer.hpp>
#include <boost/core/lightweight_test.hpp>
#include "smart_ptr.hpp"
#include <cstddef>

using namespace boost::intrusive;

//The hooks are tested with raw pointers and with a fancy pointer (smart_ptr)
//that can't be constructed from a raw pointer.

//This internal type has the hooks
template<class VoidPointer>
struct InnerNode
   : public list_base_hook< void_pointer<VoidPointer> >, public slist_base_hook< void_pointer<VoidPointer> >
   , public set_base_hook< void_pointer<VoidPointer> >,  public unordered_set_base_hook< void_pointer<VoidPointer> >
{
   list_member_hook< void_pointer<VoidPointer> >            listhook;
   slist_member_hook< void_pointer<VoidPointer> >           slisthook;
   set_member_hook< void_pointer<VoidPointer> >             sethook;
   unordered_set_member_hook< void_pointer<VoidPointer> >   usethook;
};

template<class VoidPointer>
struct MyClass
{
   explicit MyClass(int o = 0) : order(o) {}
   int order;

   InnerNode<VoidPointer> inner;

   friend bool operator < (const MyClass &l, const MyClass &r)
      { return l.order < r.order; }
   friend bool operator == (const MyClass &l, const MyClass &r)
      { return l.order == r.order; }
   friend std::size_t hash_value(const MyClass &value)
      {  return std::size_t(value.order); }
};

//The pointer types of the functors
template<class VoidPointer, class Hook>
struct HookFunctorTypes
{
   typedef Hook                                                               hook_type;
   typedef typename pointer_traits<VoidPointer>::template
      rebind_pointer<hook_type>::type                                         hook_ptr;
   typedef typename pointer_traits<VoidPointer>::template
      rebind_pointer<const hook_type>::type                                   const_hook_ptr;
   typedef MyClass<VoidPointer>                                               value_type;
   typedef typename pointer_traits<VoidPointer>::template
      rebind_pointer<value_type>::type                                        pointer;
   typedef typename pointer_traits<VoidPointer>::template
      rebind_pointer<const value_type>::type                                  const_pointer;
};

//This functor converts between MyClass and the InnerNode member hook
template<class VoidPointer, class Hook, Hook InnerNode<VoidPointer>::* P>
struct InnerMemberHookFunctor
   : HookFunctorTypes<VoidPointer, Hook>
{
   typedef HookFunctorTypes<VoidPointer, Hook>  types;
   typedef typename types::hook_type            hook_type;
   typedef typename types::hook_ptr             hook_ptr;
   typedef typename types::const_hook_ptr       const_hook_ptr;
   typedef typename types::value_type           value_type;
   typedef typename types::pointer              pointer;
   typedef typename types::const_pointer        const_pointer;

   static hook_ptr to_hook_ptr (value_type &value)
      {  return pointer_traits<hook_ptr>::pointer_to(value.inner.*P); }
   static const_hook_ptr to_hook_ptr(const value_type &value)
      {  return pointer_traits<const_hook_ptr>::pointer_to(value.inner.*P); }
   static pointer to_value_ptr(hook_ptr n)
   {
      return pointer_traits<pointer>::pointer_to(*get_parent_from_member<value_type>
         ( get_parent_from_member<InnerNode<VoidPointer> >(boost::movelib::to_raw_pointer(n), P)
         , &value_type::inner));
   }
   static const_pointer to_value_ptr(const_hook_ptr n)
   {
      return pointer_traits<const_pointer>::pointer_to(*get_parent_from_member<value_type>
         ( get_parent_from_member<InnerNode<VoidPointer> >(boost::movelib::to_raw_pointer(n), P)
         , &value_type::inner));
   }
};

//This functor converts between MyClass and the InnerNode base hook
template<class VoidPointer, class Hook>
struct InnerBaseHookFunctor
   : HookFunctorTypes<VoidPointer, Hook>
{
   typedef HookFunctorTypes<VoidPointer, Hook>  types;
   typedef typename types::hook_type            hook_type;
   typedef typename types::hook_ptr             hook_ptr;
   typedef typename types::const_hook_ptr       const_hook_ptr;
   typedef typename types::value_type           value_type;
   typedef typename types::pointer              pointer;
   typedef typename types::const_pointer        const_pointer;

   static hook_ptr to_hook_ptr (value_type &value)
      {  return pointer_traits<hook_ptr>::pointer_to(static_cast<hook_type&>(value.inner)); }

   static const_hook_ptr to_hook_ptr(const value_type &value)
      {  return pointer_traits<const_hook_ptr>::pointer_to(static_cast<const hook_type&>(value.inner)); }

   static pointer to_value_ptr(hook_ptr n)
   {
      return pointer_traits<pointer>::pointer_to(*get_parent_from_member<value_type>
         ( static_cast<InnerNode<VoidPointer>*>(boost::movelib::to_raw_pointer(n))
         , &value_type::inner));
   }

   static const_pointer to_value_ptr(const_hook_ptr n)
   {
      return pointer_traits<const_pointer>::pointer_to(*get_parent_from_member<value_type>
         ( static_cast<const InnerNode<VoidPointer>*>(boost::movelib::to_raw_pointer(n))
         , &value_type::inner));
   }
};

//Checks a container that holds "values" in this order
template<class Container, class Value, std::size_t N>
void check_container(Container &c, Value (&values)[N])
{
   const Container &cc = c;
   BOOST_TEST_EQ(c.size(), N);
   typename Container::const_iterator it = cc.begin();
   for(std::size_t i = 0; i != N; ++i, ++it){
      BOOST_TEST(&*it == &values[i]);
      BOOST_TEST(&*c.iterator_to(values[i]) == &values[i]);
      BOOST_TEST(&*cc.iterator_to(values[i]) == &values[i]);
   }
   c.clear();
   BOOST_TEST(c.empty());
}

template<class VoidPointer>
void test_function_hooks()
{
   typedef MyClass<VoidPointer>        value_t;
   typedef InnerNode<VoidPointer>      inner_t;
   typedef void_pointer<VoidPointer>   vp_t;
   typedef list_member_hook<vp_t>            list_mhook_t;
   typedef slist_member_hook<vp_t>           slist_mhook_t;
   typedef set_member_hook<vp_t>             set_mhook_t;
   typedef unordered_set_member_hook<vp_t>   uset_mhook_t;

   //Define containers
   typedef list < value_t, function_hook< InnerMemberHookFunctor<VoidPointer, list_mhook_t, &inner_t::listhook> > >   CustomListMember;
   typedef list < value_t, function_hook< InnerBaseHookFunctor<VoidPointer, list_base_hook<vp_t> > > >                 CustomListBase;
   typedef slist< value_t, function_hook< InnerMemberHookFunctor<VoidPointer, slist_mhook_t, &inner_t::slisthook> > > CustomSlistMember;
   typedef slist< value_t, function_hook< InnerBaseHookFunctor<VoidPointer, slist_base_hook<vp_t> > > >               CustomSlistBase;
   typedef set  < value_t, function_hook< InnerMemberHookFunctor<VoidPointer, set_mhook_t, &inner_t::sethook> > >     CustomSetMember;
   typedef set  < value_t, function_hook< InnerBaseHookFunctor<VoidPointer, set_base_hook<vp_t> > > >                 CustomSetBase;
   typedef unordered_set< value_t, function_hook< InnerMemberHookFunctor<VoidPointer, uset_mhook_t, &inner_t::usethook> > > CustomUSetMember;
   typedef unordered_set< value_t, function_hook< InnerBaseHookFunctor<VoidPointer, unordered_set_base_hook<vp_t> > > >     CustomUSetBase;

   value_t n[2] = { value_t(0), value_t(1) };
   CustomListBase    listbase;
   CustomListMember  listmember;
   CustomSlistBase   slistbase;
   CustomSlistMember slistmember;
   CustomSetBase     setbase;
   CustomSetMember   setmember;
   typename CustomUSetBase::bucket_type buckets_uset[1];
   CustomUSetBase    usetbase(typename CustomUSetBase::bucket_traits
      (pointer_traits<typename CustomUSetBase::bucket_ptr>::pointer_to(buckets_uset[0]), 1));
   typename CustomUSetMember::bucket_type buckets_umultiset[1];
   CustomUSetMember  usetmember(typename CustomUSetMember::bucket_traits
      (pointer_traits<typename CustomUSetMember::bucket_ptr>::pointer_to(buckets_umultiset[0]), 1));

   listbase.push_back(n[0]);     listbase.push_back(n[1]);
   listmember.push_back(n[0]);   listmember.push_back(n[1]);
   slistbase.push_front(n[1]);   slistbase.push_front(n[0]);
   slistmember.push_front(n[1]); slistmember.push_front(n[0]);
   setbase.insert(n[1]);         setbase.insert(n[0]);
   setmember.insert(n[1]);       setmember.insert(n[0]);
   //With one bucket, the last inserted value is the first one
   usetbase.insert(n[1]);        usetbase.insert(n[0]);
   usetmember.insert(n[1]);      usetmember.insert(n[0]);

   check_container(listbase, n);
   check_container(listmember, n);
   check_container(slistbase, n);
   check_container(slistmember, n);
   check_container(setbase, n);
   check_container(setmember, n);
   check_container(usetbase, n);
   check_container(usetmember, n);
}

int main()
{
   test_function_hooks<void*>();
   test_function_hooks< smart_ptr<void> >();
   return boost::report_errors();
}
