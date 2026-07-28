#include "datamodel/test_propertycontainerobject.h"

#include "gt_coreapplication.h"
#include "gt_propertymodel.h"
#include "gt_propertystructcontainer.h"

#include <QCoreApplication>

#include "gtest/gtest.h"

namespace
{

void markReadOnly(TestObject& object)
{
    auto flags = object.environmentVars.getFlags();
    object.environmentVars.setFlags(
        flags | GtPropertyStructContainer::ReadOnly
    );
}

} // namespace

TEST(TestGtPropertyModel, ReadOnlyContainerMarksInitialAndInsertedRows)
{
    TestObject object;
    markReadOnly(object);
    object.addEnvironmentVar(QStringLiteral("PATH"),
                             QStringLiteral("/usr/bin"));

    GtPropertyModel model(&object);
    model.setObject(&object, object.environmentVars);

    ASSERT_EQ(model.rowCount(), 1);
    EXPECT_TRUE(
        model.index(0, 0).data(GtPropertyModel::ReadOnlyRole).toBool()
    );

    object.addEnvironmentVar(QStringLiteral("LD_DEBUG"),
                             QStringLiteral("1"));

    ASSERT_EQ(model.rowCount(), 2);
    EXPECT_TRUE(
        model.index(1, 0).data(GtPropertyModel::ReadOnlyRole).toBool()
    );
}

TEST(TestGtPropertyModel, ReadOnlyContainerRejectsModelAddAndRemove)
{
    GtCoreApplication application(
        QCoreApplication::instance(), GtCoreApplication::AppMode::Batch
    );
    application.init();

    TestObject object;
    markReadOnly(object);
    object.addEnvironmentVar(QStringLiteral("PATH"),
                             QStringLiteral("/usr/bin"));

    GtPropertyModel model(&object);
    model.setObject(&object, object.environmentVars);

    auto const added = model.addNewStructContainerEntry(
        object.environmentVars,
        QStringLiteral("EnvironmentVarsStruct")
    );
    EXPECT_FALSE(added.isValid());
    EXPECT_EQ(object.environmentVars.size(), 1u);

    model.removeStructContainerEntry(model.index(0, 0));
    EXPECT_EQ(object.environmentVars.size(), 1u);
    EXPECT_EQ(model.rowCount(), 1);
}

TEST(TestGtPropertyModel, ReadOnlyContainerAllowsOwnerReconciliation)
{
    TestObject object;
    markReadOnly(object);

    GtPropertyModel model(&object);
    model.setObject(&object, object.environmentVars);

    object.addEnvironmentVar(QStringLiteral("PATH"),
                             QStringLiteral("/usr/bin"));
    ASSERT_EQ(object.environmentVars.size(), 1u);
    ASSERT_EQ(model.rowCount(), 1);

    object.environmentVars.removeEntry(object.environmentVars.begin());
    EXPECT_EQ(object.environmentVars.size(), 0u);
    EXPECT_EQ(model.rowCount(), 0);
}

TEST(TestGtPropertyModel, WritableContainerAllowsModelAddAndRemove)
{
    GtCoreApplication application(
        QCoreApplication::instance(), GtCoreApplication::AppMode::Batch
    );
    application.init();

    TestObject object;

    GtPropertyModel model(&object);
    model.setObject(&object, object.environmentVars);

    auto const added = model.addNewStructContainerEntry(
        object.environmentVars,
        QStringLiteral("EnvironmentVarsStruct")
    );
    ASSERT_TRUE(added.isValid());
    ASSERT_EQ(object.environmentVars.size(), 1u);
    ASSERT_EQ(model.rowCount(), 1);

    model.removeStructContainerEntry(added);
    EXPECT_EQ(object.environmentVars.size(), 0u);
    EXPECT_EQ(model.rowCount(), 0);
}
