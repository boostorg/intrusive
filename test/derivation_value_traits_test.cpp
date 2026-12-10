//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2026-2026.
// Distributed under the Boost Software License, Version 1.0.
// (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/intrusive for documentation.
//
//////////////////////////////////////////////////////////////////////////////

//derivation_value_traits must work with pointers that can't be constructed
//from a raw pointer and with values that overload operator&
#include <boost/intrusive/derivation_value_traits.hpp>
#include <boost/intrusive/list.hpp>
#include <boost/intrusive/detail/list_node.hpp>
#include <boost/core/lightweight_test.hpp>
#include "smart_ptr.hpp"

namespace bi = boost::intrusive;

template<class VoidPointer>
struct value
   : public bi::list_node<VoidPointer>
{
   explicit value(int v) : v_(v) {}
   int v_;
};

//The library must not use this operator
struct value_with_address_of
   : public value<void*>
{
   explicit value_with_address_of(int v) : value<void*>(v) {}
   void operator&() const {}
};

template<class VoidPointer, class Value>
void test_derivation_value_traits()
{
   typedef Value value_t;
   typedef bi::list_node_traits<VoidPointer> node_traits;
   typedef bi::derivation_value_traits<value_t, node_traits, bi::normal_link> value_traits;
   typedef bi::list<value_t, bi::value_traits<value_traits> > list_t;

   value_t a(1), b(2);
   list_t l;
   l.push_back(a);
   l.push_back(b);
   BOOST_TEST_EQ(l.front().v_, 1);
   BOOST_TEST_EQ(l.back().v_, 2);
   const list_t &cl = l;
   BOOST_TEST_EQ(cl.iterator_to(b)->v_, 2);
   BOOST_TEST_EQ(l.iterator_to(a)->v_, 1);
   l.clear();
}

int main()
{
   test_derivation_value_traits<void*, value<void*> >();
   test_derivation_value_traits<void*, value_with_address_of>();
   test_derivation_value_traits< bi::smart_ptr<void>, value<bi::smart_ptr<void> > >();
   return boost::report_errors();
}
