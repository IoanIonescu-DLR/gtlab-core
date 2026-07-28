/* GTlab - Gas Turbine laboratory
 *
 * SPDX-License-Identifier: MPL-2.0+
 * SPDX-FileCopyrightText: 2026 German Aerospace Center (DLR)
 */

#include <QApplication>
#include <QByteArray>

#include "gt_application.h"
#include "gt_object.h"
#include "gt_propertystructcontainer.h"
#include "gt_stringproperty.h"
#include "gt_structproperty.h"

// Test the two production add paths without widening the widget's API.
#define private public
#include "gt_propertycontainerwidget.h"
#undef private

#include "gtest/gtest.h"

namespace
{

class PropertyContainerObject : public GtObject
{
public:
    PropertyContainerObject()
    {
        GtPropertyStructDefinition definition("EnvironmentVarsStruct");
        definition.defineMember("name", gt::makeStringProperty());
        definition.defineMember("value", gt::makeStringProperty());

        environmentVars.registerAllowedType(definition);
        registerPropertyStructContainer(environmentVars);
        setObjectName("testobject");
    }

    GtPropertyStructContainer environmentVars{"environmentVars", "variables"};
};

void markReadOnly(PropertyContainerObject& object)
{
    object.environmentVars.setFlags(
        object.environmentVars.getFlags() | GtPropertyStructContainer::ReadOnly
    );
}

} // namespace

TEST(TestGtPropertyContainerWidget, ReadOnlyContainerRejectsButtonAddPath)
{
    PropertyContainerObject object;
    markReadOnly(object);
    GtPropertyContainerWidget widget(&object, object.environmentVars);

    widget.addNewEntry();
    EXPECT_EQ(object.environmentVars.size(), 0u);
}

TEST(TestGtPropertyContainerWidget, ReadOnlyContainerRejectsTypedAddPath)
{
    PropertyContainerObject object;
    markReadOnly(object);
    GtPropertyContainerWidget widget(&object, object.environmentVars);

    widget.addNewEntry(object.environmentVars,
                       QStringLiteral("EnvironmentVarsStruct"));
    EXPECT_EQ(object.environmentVars.size(), 0u);
}

TEST(TestGtPropertyContainerWidget, WritableContainerAllowsButtonAddPath)
{
    PropertyContainerObject object;
    GtPropertyContainerWidget widget(&object, object.environmentVars);

    widget.addNewEntry();

    EXPECT_EQ(object.environmentVars.size(), 1u);
}

int main(int argc, char** argv)
{
    qputenv("QT_QPA_PLATFORM", QByteArrayLiteral("offscreen"));
    QApplication qtApplication(argc, argv);
    GtApplication gtApplication(&qtApplication);
    gtApplication.init();

    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
