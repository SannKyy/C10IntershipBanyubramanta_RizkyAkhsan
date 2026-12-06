from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration, PathJoinSubstitution
from launch_ros.actions import Node
from launch_ros.substitutions import FindPackageShare


def generate_launch_description():
    layout = LaunchConfiguration('layout')

    config_file = PathJoinSubstitution([
        FindPackageShare('controller'), 'config', [layout, '.yaml'],
    ])

    return LaunchDescription([
        DeclareLaunchArgument(
            'layout', default_value='sdl',
            description="Layout joystick: 'sdl' (default Jazzy) atau 'xpad'"),

        Node(
            package='joy',
            executable='joy_node',
            name='joy_node',
            parameters=[{'deadzone': 0.05, 'autorepeat_rate': 20.0}],
        ),
        Node(
            package='controller',
            executable='controller_node',
            name='joy_controller',
            output='screen',
            parameters=[config_file],
        ),
    ])
