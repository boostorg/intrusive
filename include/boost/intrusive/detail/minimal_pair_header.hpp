/////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga  2014-2015
//
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/intrusive for documentation.
//
/////////////////////////////////////////////////////////////////////////////
#ifndef BOOST_INTRUSIVE_DETAIL_MINIMAL_PAIR_HEADER_HPP
#define BOOST_INTRUSIVE_DETAIL_MINIMAL_PAIR_HEADER_HPP
#
#if defined(BOOST_HAS_PRAGMA_ONCE)
#  pragma once
#endif
#
#ifndef BOOST_CONFIG_HPP
#  include <boost/config.hpp>
#endif
#
#//Try to avoid including <utility>, as it's quite big in C++11
#if defined(BOOST_GNU_STDLIB)
#  include <bits/c++config.h>   //stl_pair.h does not include it in GCC 4.1/4.2 and in GCC 12+ C++03 mode
#  include <bits/stl_pair.h>
#elif defined(_LIBCPP_VERSION) && (__cplusplus >= 201103L) && defined(__has_include)
#  //libc++ 13+ defines std::pair in <__utility/pair.h>. Use __has_include and not
#  //_LIBCPP_VERSION, as Apple libc++ has its own version numbers. C++03 is excluded
#  //because libc++ can use frozen C++03 headers. Clang modules are excluded for
#  //libc++ < 17 because the header is private in the libc++ 13-16 module map.
#  //__has_feature(modules) is also true in C++20 mode without -fmodules.
#  if (_LIBCPP_VERSION < 170000) && defined(__has_feature)
#     if __has_feature(modules)
#        define BOOST_INTRUSIVE_MINIMAL_PAIR_USE_UTILITY
#     endif
#  endif
#  if !defined(BOOST_INTRUSIVE_MINIMAL_PAIR_USE_UTILITY) && __has_include(<__utility/pair.h>)
#     include <__utility/pair.h>
#  else
#     include <utility>
#  endif
#  undef BOOST_INTRUSIVE_MINIMAL_PAIR_USE_UTILITY
#else
#  include <utility>    //Fallback (MSVC/Dinkumware: std::pair is only defined in <utility>)
#endif
#
#endif //BOOST_INTRUSIVE_DETAIL_MINIMAL_PAIR_HEADER_HPP
