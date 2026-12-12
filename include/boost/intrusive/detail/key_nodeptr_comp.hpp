/////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga  2014-2014
//
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/intrusive for documentation.
//
/////////////////////////////////////////////////////////////////////////////

#ifndef BOOST_INTRUSIVE_DETAIL_KEY_NODEPTR_COMP_HPP
#define BOOST_INTRUSIVE_DETAIL_KEY_NODEPTR_COMP_HPP

#ifndef BOOST_CONFIG_HPP
#  include <boost/config.hpp>
#endif

#if defined(BOOST_HAS_PRAGMA_ONCE)
#  pragma once
#endif

#include <boost/intrusive/detail/workaround.hpp>

#include <boost/intrusive/detail/mpl.hpp>
#include <boost/intrusive/detail/tree_value_compare.hpp>


namespace boost {
namespace intrusive {
namespace detail {

//Calls a comparison object through a reference, so that key_nodeptr_comp and
//its copies do not copy the comparison object. If KeyTypeKeyCompare is const,
//only the const operator() of the comparison object is called. It is not
//assignable, as key_nodeptr_comp.
template<class KeyTypeKeyCompare>
class key_nodeptr_comp_ref
{
   KeyTypeKeyCompare &comp_;

   public:
   BOOST_INTRUSIVE_FORCEINLINE explicit key_nodeptr_comp_ref(KeyTypeKeyCompare &kcomp) BOOST_NOEXCEPT
      :  comp_(kcomp)
   {}

   template<class T1>
   BOOST_INTRUSIVE_FORCEINLINE bool operator()(const T1 &t1) const
   {  return comp_(t1);  }

   template<class T1, class T2>
   BOOST_INTRUSIVE_FORCEINLINE bool operator()(const T1 &t1, const T2 &t2) const
   {  return comp_(t1, t2);  }
};

template < class KeyTypeKeyCompare
         , class ValueTraits
         , class KeyOfValue
         >
struct key_nodeptr_comp_types
{
   typedef ValueTraits                                   value_traits;
   typedef typename value_traits::value_type             value_type;
   typedef typename value_traits::node_ptr               node_ptr;
   typedef typename value_traits::const_node_ptr         const_node_ptr;
   typedef typename detail::if_c
            < detail::is_same<KeyOfValue, void>::value
            , detail::identity<value_type>
            , KeyOfValue
            >::type                                      key_of_value;
   typedef typename remove_const<KeyTypeKeyCompare>::type  key_compare_nc;
   //An empty comparison object is copied (it uses no space). A function pointer
   //is copied (a reference to it would add an indirection). Other comparison
   //objects are called through a reference: the comparison object must exist
   //while key_nodeptr_comp and its copies are used.
   typedef typename detail::if_c
            < is_empty<key_compare_nc>::value || ::boost::move_detail::is_pointer<key_compare_nc>::value
            , key_compare_nc
            , key_nodeptr_comp_ref<KeyTypeKeyCompare>
            >::type                                      stored_compare;
   typedef tree_value_compare
      <typename ValueTraits::pointer, stored_compare, key_of_value>         base_t;
};

//This function object transforms a key comparison type to
//a function that can compare nodes or nodes with nodes or keys.
//KeyTypeKeyCompare is const for the comparison objects of the containers:
//they are not modified, so their const operator() is used.
template < class KeyTypeKeyCompare
         , class ValueTraits
         , class KeyOfValue = void
         >
struct key_nodeptr_comp
   //Use public inheritance to avoid MSVC bugs with closures
   :  public key_nodeptr_comp_types<KeyTypeKeyCompare, ValueTraits, KeyOfValue>::base_t
{
private:
   struct sfinae_type;

public:
   typedef key_nodeptr_comp_types<KeyTypeKeyCompare, ValueTraits, KeyOfValue> types_t;
   typedef typename types_t::value_traits          value_traits;
   typedef typename types_t::value_type            value_type;
   typedef typename types_t::node_ptr              node_ptr;
   typedef typename types_t::const_node_ptr        const_node_ptr;
   typedef typename types_t::base_t                base_t;
   typedef typename types_t::stored_compare        stored_compare;
   typedef typename types_t::key_of_value          key_of_value;

   template <class P1>
   struct is_same_or_nodeptr_convertible
   {
      static const bool same_type = is_same<P1,const_node_ptr>::value || is_same<P1,node_ptr>::value;
      static const bool value = same_type || is_convertible<P1, const_node_ptr>::value;
   };

   BOOST_INTRUSIVE_FORCEINLINE const base_t &base() const
   {  return *this; }

   BOOST_INTRUSIVE_FORCEINLINE base_t &base()
   {  return *this; }

   BOOST_INTRUSIVE_FORCEINLINE key_nodeptr_comp(KeyTypeKeyCompare &kcomp, const ValueTraits *traits)
      :  base_t(stored_compare(kcomp)), traits_(traits)
   {}

   //pred(pnode)
   template<class T1>
   BOOST_INTRUSIVE_FORCEINLINE bool operator()(const T1 &t1, typename enable_if_c< is_same_or_nodeptr_convertible<T1>::value, sfinae_type* >::type = 0) const
   {  return base().get()(key_of_value()(*traits_->to_value_ptr(t1)));  }

   //pred(pnode), non-const version to support predicates with non-const operator()
   template<class T1>
   BOOST_INTRUSIVE_FORCEINLINE bool operator()(const T1 &t1, typename enable_if_c< is_same_or_nodeptr_convertible<T1>::value, sfinae_type* >::type = 0)
   {  return base().get()(key_of_value()(*traits_->to_value_ptr(t1)));  }

   //operator() 2 arg
   //pred(pnode, pnode)
   template<class T1, class T2>
   inline bool operator()
      (const T1 &t1, const T2 &t2, typename enable_if_c< is_same_or_nodeptr_convertible<T1>::value && is_same_or_nodeptr_convertible<T2>::value, sfinae_type* >::type = 0) const
   {  return base().get()(key_of_value()(this->priv_value(t1)), key_of_value()(this->priv_value(t2)));  }

   //pred(pnode, pnode), non-const version to support predicates with non-const operator()
   template<class T1, class T2>
   inline bool operator()
      (const T1 &t1, const T2 &t2, typename enable_if_c< is_same_or_nodeptr_convertible<T1>::value && is_same_or_nodeptr_convertible<T2>::value, sfinae_type* >::type = 0)
   {  return base().get()(key_of_value()(*traits_->to_value_ptr(t1)), key_of_value()(*traits_->to_value_ptr(t2)));  }

   //pred(pnode, key)
   template<class T1, class T2>
   inline bool operator()
      (const T1 &t1, const T2 &t2, typename enable_if_c< is_same_or_nodeptr_convertible<T1>::value && !is_same_or_nodeptr_convertible<T2>::value, sfinae_type* >::type = 0) const
   {  return base().get()(key_of_value()(this->priv_value(t1)), t2);  }

   //pred(key, pnode)
   template<class T1, class T2>
   inline bool operator()
      (const T1 &t1, const T2 &t2, typename enable_if_c< !is_same_or_nodeptr_convertible<T1>::value && is_same_or_nodeptr_convertible<T2>::value, sfinae_type* >::type = 0) const
   {  return base().get()(t1, key_of_value()(this->priv_value(t2)));  }

   //pred(key, key)
   template<class T1, class T2>
   inline bool operator()
      (const T1 &t1, const T2 &t2, typename enable_if_c< !is_same_or_nodeptr_convertible<T1>::value && !is_same_or_nodeptr_convertible<T2>::value, sfinae_type* >::type = 0) const
   {  return base()(t1, t2);  }

   const ValueTraits *const traits_;

   private:
   //Converts a (possibly smart) reference to the value to a raw reference,
   //so that key_of_value receives a value_type
   template<class T1>
   BOOST_INTRUSIVE_FORCEINLINE const value_type &priv_value(const T1 &t1) const
   {  return *traits_->to_value_ptr(t1);  }
};

}  //namespace detail{
}  //namespace intrusive{
}  //namespace boost{

#endif //BOOST_INTRUSIVE_DETAIL_KEY_NODEPTR_COMP_HPP
