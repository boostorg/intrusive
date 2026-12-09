/////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga  2015-2015.
//
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/intrusive for documentation.
//
/////////////////////////////////////////////////////////////////////////////
#ifndef BOOST_INTRUSIVE_TEST_TEST_COMMON_HPP
#define BOOST_INTRUSIVE_TEST_TEST_COMMON_HPP

#include <boost/intrusive/bs_set_hook.hpp>
#include <boost/intrusive/detail/mpl.hpp>
#include "bptr_value.hpp"

namespace boost {
namespace intrusive {

template <class KeyOfValueOption, class Container>
struct key_type_tester
{
   struct empty_default
   {  typedef void key_of_value;  };

   typedef typename Container::value_type value_type;

   BOOST_INTRUSIVE_STATIC_ASSERT(( boost::intrusive::detail::is_same< KeyOfValueOption, void >::value ||
                                   boost::intrusive::detail::is_same< KeyOfValueOption
                                                                    , key_of_value<int_holder_key_of_value<value_type> >
                                                                    >::value ||
                                   boost::intrusive::detail::is_same< KeyOfValueOption
                                                                    , key_of_value<offset_value_key_of_value<value_type> >
                                                                    >::value ));

   //void means the identity
   typedef typename pack_options< empty_default, KeyOfValueOption >::type::key_of_value key_of_value_opt_t;
   typedef typename boost::intrusive::detail::if_c
      < boost::intrusive::detail::is_same<key_of_value_opt_t, void>::value
      , boost::intrusive::detail::identity<value_type>
      , key_of_value_opt_t
      >::type key_of_value_t;

   BOOST_INTRUSIVE_STATIC_ASSERT(( boost::intrusive::detail::is_same< typename Container::key_of_value
                                                                    , key_of_value_t >::value ));
   BOOST_INTRUSIVE_STATIC_ASSERT(( boost::intrusive::detail::is_same< typename Container::key_type
                                                                    , typename key_of_value_t::type >::value ));
   static const bool value = true;
};

}  //namespace intrusive {
}  //namespace boost {

#endif //BOOST_INTRUSIVE_TEST_TEST_COMMON_HPP
