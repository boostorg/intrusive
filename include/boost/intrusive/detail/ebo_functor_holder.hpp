/////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Joaquin M Lopez Munoz  2006-2013
// (C) Copyright Ion Gaztanaga          2014-2014
//
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/intrusive for documentation.
//
/////////////////////////////////////////////////////////////////////////////

#ifndef BOOST_INTRUSIVE_DETAIL_EBO_HOLDER_HPP
#define BOOST_INTRUSIVE_DETAIL_EBO_HOLDER_HPP

#ifndef BOOST_CONFIG_HPP
#  include <boost/config.hpp>
#endif

#if defined(BOOST_HAS_PRAGMA_ONCE)
#  pragma once
#endif

#include <boost/intrusive/detail/workaround.hpp>
#include <boost/intrusive/detail/mpl.hpp>   //enable_if_c, is_convertible
#include <boost/move/utility_core.hpp>
#include <boost/move/detail/type_traits.hpp>

namespace boost {
namespace intrusive {
namespace detail {

//A pointer (e.g. a function pointer) or a final class can't be a base class:
//StoreAsMember selects a specialization that stores T as a member
template< typename T, typename Tag = void
        , bool StoreAsMember = ::boost::move_detail::is_pointer<T>::value ||
                               ::boost::move_detail::is_final<T>::value>
class ebo_functor_holder
   :  public T
{
   BOOST_COPYABLE_AND_MOVABLE(ebo_functor_holder)

   public:
   typedef T functor_type;

   BOOST_INTRUSIVE_FORCEINLINE ebo_functor_holder()
      BOOST_NOEXCEPT_IF(::boost::move_detail::is_nothrow_default_constructible<T>::value)
      : T()
   {}

   BOOST_INTRUSIVE_FORCEINLINE explicit ebo_functor_holder(const T &t)
      BOOST_NOEXCEPT_IF(::boost::move_detail::is_nothrow_copy_constructible<T>::value)
      : T(t)
   {}

   BOOST_INTRUSIVE_FORCEINLINE explicit ebo_functor_holder(BOOST_RV_REF(T) t)
      BOOST_NOEXCEPT_IF(::boost::move_detail::is_nothrow_move_constructible<T>::value)
      : T(::boost::move(t))
   {}

   template<class Arg>
   BOOST_INTRUSIVE_FORCEINLINE explicit ebo_functor_holder
      ( BOOST_FWD_REF(Arg) arg
      , typename enable_if_c<!is_convertible<Arg, const T&>::value>::type* = 0)
      BOOST_NOEXCEPT_IF(BOOST_NOEXCEPT_EXPR(T(::boost::move_detail::declval<Arg>())))
      : T(::boost::forward<Arg>(arg))
   {}

   template<class Arg1, class Arg2>
   BOOST_INTRUSIVE_FORCEINLINE ebo_functor_holder(BOOST_FWD_REF(Arg1) arg1, BOOST_FWD_REF(Arg2) arg2)
      BOOST_NOEXCEPT_IF(BOOST_NOEXCEPT_EXPR(T(::boost::move_detail::declval<Arg1>(), ::boost::move_detail::declval<Arg2>())))
      : T(::boost::forward<Arg1>(arg1), ::boost::forward<Arg2>(arg2))
   {}

   //Defaulted: keeps the holder trivially copyable (passed in registers)
   #if !defined(BOOST_NO_CXX11_DEFAULTED_FUNCTIONS)
   inline ebo_functor_holder(const ebo_functor_holder &x) = default;
   inline ebo_functor_holder& operator=(const ebo_functor_holder &x) = default;
   #else
   BOOST_INTRUSIVE_FORCEINLINE ebo_functor_holder(const ebo_functor_holder &x)
      : T(static_cast<const T&>(x))
   {}

   inline ebo_functor_holder& operator=(BOOST_COPY_ASSIGN_REF(ebo_functor_holder) x)
   {
      const ebo_functor_holder&r = x;
      static_cast<T&>(*this) = static_cast<const T&>(r);
      return *this;
   }
   #endif

   #if !defined(BOOST_NO_CXX11_DEFAULTED_MOVES)
   inline ebo_functor_holder(ebo_functor_holder &&x) = default;
   inline ebo_functor_holder& operator=(ebo_functor_holder &&x) = default;
   #else
   BOOST_INTRUSIVE_FORCEINLINE ebo_functor_holder(BOOST_RV_REF(ebo_functor_holder) x)
      : T(BOOST_MOVE_BASE(T, x))
   {}

   inline ebo_functor_holder& operator=(BOOST_RV_REF(ebo_functor_holder) x)
   {
      static_cast<T&>(*this) = ::boost::move(static_cast<T&>(x));
      return *this;
   }
   #endif

   inline ebo_functor_holder& operator=(const T &t)
      BOOST_NOEXCEPT_IF(::boost::move_detail::is_nothrow_copy_assignable<T>::value)
   {
      static_cast<T&>(*this) = t;
      return *this;
   }

   inline ebo_functor_holder& operator=(BOOST_RV_REF(T) t)
      BOOST_NOEXCEPT_IF(::boost::move_detail::is_nothrow_move_assignable<T>::value)
   {
      static_cast<T&>(*this) = ::boost::move(t);
      return *this;
   }

   BOOST_INTRUSIVE_FORCEINLINE T&       get(){return *this;}
   BOOST_INTRUSIVE_FORCEINLINE const T& get()const{return *this;}
};

template<typename T, typename Tag>
class ebo_functor_holder<T, Tag, true>
{
   BOOST_COPYABLE_AND_MOVABLE(ebo_functor_holder)

   public:
   typedef T functor_type;

   BOOST_INTRUSIVE_FORCEINLINE ebo_functor_holder()
      BOOST_NOEXCEPT_IF(::boost::move_detail::is_nothrow_default_constructible<T>::value)
      : t_()
   {}

   BOOST_INTRUSIVE_FORCEINLINE explicit ebo_functor_holder(const T &t)
      BOOST_NOEXCEPT_IF(::boost::move_detail::is_nothrow_copy_constructible<T>::value)
      : t_(t)
   {}

   BOOST_INTRUSIVE_FORCEINLINE explicit ebo_functor_holder(BOOST_RV_REF(T) t)
      BOOST_NOEXCEPT_IF(::boost::move_detail::is_nothrow_move_constructible<T>::value)
      : t_(::boost::move(t))
   {}

   template<class Arg>
   BOOST_INTRUSIVE_FORCEINLINE explicit ebo_functor_holder
      ( BOOST_FWD_REF(Arg) arg
      , typename enable_if_c<!is_convertible<Arg, const T&>::value>::type* = 0)
      BOOST_NOEXCEPT_IF(BOOST_NOEXCEPT_EXPR(T(::boost::move_detail::declval<Arg>())))
      : t_(::boost::forward<Arg>(arg))
   {}

   template<class Arg1, class Arg2>
   BOOST_INTRUSIVE_FORCEINLINE ebo_functor_holder(BOOST_FWD_REF(Arg1) arg1, BOOST_FWD_REF(Arg2) arg2)
      BOOST_NOEXCEPT_IF(BOOST_NOEXCEPT_EXPR(T(::boost::move_detail::declval<Arg1>(), ::boost::move_detail::declval<Arg2>())))
      : t_(::boost::forward<Arg1>(arg1), ::boost::forward<Arg2>(arg2))
   {}

   //Defaulted: keeps the holder trivially copyable (passed in registers)
   #if !defined(BOOST_NO_CXX11_DEFAULTED_FUNCTIONS)
   inline ebo_functor_holder(const ebo_functor_holder &x) = default;
   inline ebo_functor_holder& operator=(const ebo_functor_holder &x) = default;
   #else
   BOOST_INTRUSIVE_FORCEINLINE ebo_functor_holder(const ebo_functor_holder &x)
      : t_(x.t_)
   {}

   inline ebo_functor_holder& operator=(BOOST_COPY_ASSIGN_REF(ebo_functor_holder) x)
   {
      this->t_ = x.t_;
      return *this;
   }
   #endif

   #if !defined(BOOST_NO_CXX11_DEFAULTED_MOVES)
   inline ebo_functor_holder(ebo_functor_holder &&x) = default;
   inline ebo_functor_holder& operator=(ebo_functor_holder &&x) = default;
   #else
   BOOST_INTRUSIVE_FORCEINLINE ebo_functor_holder(BOOST_RV_REF(ebo_functor_holder) x)
      : t_(::boost::move(x.t_))
   {}

   inline ebo_functor_holder& operator=(BOOST_RV_REF(ebo_functor_holder) x)
   {
      this->t_ = ::boost::move(x.t_);
      return *this;
   }
   #endif

   inline ebo_functor_holder& operator=(const T &t)
      BOOST_NOEXCEPT_IF(::boost::move_detail::is_nothrow_copy_assignable<T>::value)
   {
      this->t_ = t;
      return *this;
   }

   inline ebo_functor_holder& operator=(BOOST_RV_REF(T) t)
      BOOST_NOEXCEPT_IF(::boost::move_detail::is_nothrow_move_assignable<T>::value)
   {
      this->t_ = ::boost::move(t);
      return *this;
   }

   BOOST_INTRUSIVE_FORCEINLINE T&       get(){return t_;}
   BOOST_INTRUSIVE_FORCEINLINE const T& get()const{return t_;}

   private:
   //Takes no space if T is empty and the compiler supports the attribute
   BOOST_ATTRIBUTE_NO_UNIQUE_ADDRESS T t_;
};

}  //namespace detail {
}  //namespace intrusive {
}  //namespace boost {

#endif   //#ifndef BOOST_INTRUSIVE_DETAIL_EBO_HOLDER_HPP
