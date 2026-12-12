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

#ifndef BOOST_INTRUSIVE_DETAIL_ITERATOR_HPP
#define BOOST_INTRUSIVE_DETAIL_ITERATOR_HPP

#ifndef BOOST_CONFIG_HPP
#  include <boost/config.hpp>
#endif

#if defined(BOOST_HAS_PRAGMA_ONCE)
#  pragma once
#endif

#include <cstddef>
#include <boost/intrusive/detail/std_fwd.hpp>
#include <boost/intrusive/detail/workaround.hpp>
#include <boost/move/detail/iterator_traits.hpp>
#include <boost/move/detail/iterator_utils.hpp>
#include <boost/move/detail/type_traits.hpp>   //declval, is_nothrow_copy_constructible

namespace boost {
namespace intrusive {

using boost::movelib::iterator_traits;
using boost::movelib::iter_difference;
using boost::movelib::iter_value;
using boost::movelib::iter_category;
using boost::movelib::iter_size;

//Traversal traits (see boost::movelib::is_input_or_better_iterator)
using boost::movelib::is_input_or_better_iterator;
using boost::movelib::is_input_iterator;
using boost::movelib::is_forward_or_better_iterator;
using boost::movelib::is_forward_iterator;
using boost::movelib::is_bidirectional_or_better_iterator;
using boost::movelib::is_bidirectional_iterator;
using boost::movelib::is_random_access_or_better_iterator;
using boost::movelib::is_random_access_iterator;
using boost::movelib::is_contiguous_iterator;

//The traversal of the iterator selects the algorithm (see boost::movelib::is_input_or_better_iterator)
using boost::movelib::iterator_advance;
using boost::movelib::make_iterator_advance;
using boost::movelib::iterator_uadvance;
using boost::movelib::make_iterator_uadvance;
using boost::movelib::iterator_distance;
using boost::movelib::iterator_udistance;
using boost::movelib::iterator_next;
using boost::movelib::iterator_unext;

////////////////////
//    iterator
////////////////////
template<class Category, class T, class Difference, class Pointer, class Reference>
struct iterator
{
   typedef Category     iterator_category;
   typedef T            value_type;
   typedef Difference   difference_type;
   typedef Pointer      pointer;
   typedef Reference    reference;
};

////////////////////////////////////////
// iterator_arrow_result
////////////////////////////////////////

template<class I>
BOOST_INTRUSIVE_FORCEINLINE typename iterator_traits<I>::pointer iterator_arrow_result(const I &i)
{  return i.operator->();  }

template<class T>
BOOST_INTRUSIVE_FORCEINLINE T * iterator_arrow_result(T *p)
{  return p;   }

namespace detail {

////////////////////////////////////////
// is_nothrow_range_iterator
////////////////////////////////////////

//Declared only: a call converts the argument to T as a function parameter does
template<class T>
T nothrow_range_implicit_conversion(T) BOOST_NOEXCEPT;

//True if all the operations that a function taking the range [b, e) uses on the
//iterator are noexcept.
template<class It, class Ref>
struct is_nothrow_range_iterator
{
   static const bool value =
      ::boost::move_detail::is_nothrow_copy_constructible<It>::value &&
      BOOST_NOEXCEPT_EXPR(::boost::move_detail::declval<It&>().~It()) &&
      BOOST_NOEXCEPT_EXPR(static_cast<bool>(::boost::move_detail::declval<It&>() != ::boost::move_detail::declval<It&>())) &&
      BOOST_NOEXCEPT_EXPR(++::boost::move_detail::declval<It&>()) &&
      BOOST_NOEXCEPT_EXPR(nothrow_range_implicit_conversion<Ref>(*::boost::move_detail::declval<It&>()));
};

}  //namespace detail {

} //namespace intrusive
} //namespace boost

#endif //BOOST_INTRUSIVE_DETAIL_ITERATOR_HPP
